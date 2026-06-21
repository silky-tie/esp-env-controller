#!/usr/bin/env python3
"""
ESP-Botanic Webhook Receiver
Listens on 0.0.0.0:8766

Endpoints:
  GET  /tasks            — Vikunja proxy: filtered minimal task list for ESP32
  POST /vikunja-webhook  — Vikunja reminder/overdue events → email
  POST /send-email       — Direct email send (manual/testing)
  POST /clear-task       — Clear dedup history for a task
  GET  /health           — Health check
  GET  /                 — Service info
"""

import json
import logging
import os
import fcntl
import subprocess
import urllib.request
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT         = int(os.getenv("ESP_WEBHOOK_PORT", 8766))
LOG_FILE     = "/home/tyler/log/gh-webhook-receiver.log"
CONFIG_FILE  = "/home/tyler/repo/sysadmin/control/config/gh-email.conf"
HISTORY_FILE = "/tmp/esp-botanic-email-history.json"

# ── Vikunja proxy config ───────────────────────────────────────
# Set these in the systemd service Environment= lines
VIKUNJA_URL        = os.getenv("VIKUNJA_URL",        "http://192.168.1.104:3456")
VIKUNJA_TOKEN      = os.getenv("VIKUNJA_TOKEN",       "")
VIKUNJA_PROJECT_ID = int(os.getenv("VIKUNJA_PROJECT_ID", "3"))
ESP_LABEL          = "esp-botanic"

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    handlers=[
        logging.FileHandler(LOG_FILE),
        logging.StreamHandler()
    ]
)
log = logging.getLogger(__name__)


# ═══════════════════════════════════════════════════════════════
#  VIKUNJA TASK PROXY
#  Fetches tasks from Vikunja, filters by label, returns minimal
#  flat JSON the ESP32 can parse with a small StaticJsonDocument
# ═══════════════════════════════════════════════════════════════

MONTHS = ["","Jan","Feb","Mar","Apr","May","Jun",
          "Jul","Aug","Sep","Oct","Nov","Dec"]

PRIORITY_MAP = {0:"low", 1:"low", 2:"medium", 3:"medium", 4:"high", 5:"high"}


def _days_until(due_str):
    """Return days until due date. Negative = overdue. None = no date."""
    if not due_str or due_str.startswith("0001"):
        return None
    try:
        due = datetime.fromisoformat(due_str.replace("Z", "+00:00"))
        now = datetime.now(timezone.utc)
        return (due.date() - now.date()).days
    except ValueError:
        return None


def _fmt_due(due_str):
    """Return human-readable date string e.g. '21 Jun 2026'."""
    if not due_str or due_str.startswith("0001"):
        return ""
    try:
        dt = datetime.fromisoformat(due_str.replace("Z", "+00:00"))
        return f"{dt.day:02d} {MONTHS[dt.month]} {dt.year}"
    except (ValueError, IndexError):
        return ""


def _state(days):
    """Derive state string from days until due."""
    if days is None:  return "pending"
    if days <= -7:    return "critical"
    if days <   0:    return "overdue"
    if days <=  1:    return "due"
    return "pending"


def fetch_esp_tasks():
    """
    Fetch all tasks for the project from Vikunja, filter to those
    labelled esp-botanic, return a minimal list sorted worst-first.
    Raises on network/parse error.
    """
    url = f"{VIKUNJA_URL}/api/v1/projects/{VIKUNJA_PROJECT_ID}/tasks?per_page=50"
    req = urllib.request.Request(
        url,
        headers={"Authorization": f"Bearer {VIKUNJA_TOKEN}"}
    )
    with urllib.request.urlopen(req, timeout=5) as resp:
        tasks = json.loads(resp.read())

    out = []
    for t in tasks:
        if t.get("done"):
            continue
        labels = t.get("labels") or []
        if not any(l.get("title", "").lower() == ESP_LABEL for l in labels):
            continue

        days = _days_until(t.get("due_date", ""))
        repeat_secs = t.get("repeat_after") or 0

        out.append({
            "id":      t["id"],
            "title":   t["title"],
            "due":     _fmt_due(t.get("due_date", "")),
            "days":    days if days is not None else 9999,
            "state":   _state(days),
            "repeat":  repeat_secs // 86400,
            "priority": PRIORITY_MAP.get(t.get("priority", 0), "low"),
        })

    # Sort: critical → overdue → due → pending, then soonest first
    STATE_ORDER = {"critical": 0, "overdue": 1, "due": 2, "pending": 3}
    out.sort(key=lambda t: (STATE_ORDER.get(t["state"], 9), t["days"]))

    log.info("Vikunja proxy: %d esp-botanic task(s) returned", len(out))
    return out


# ═══════════════════════════════════════════════════════════════
#  EMAIL CONFIG
# ═══════════════════════════════════════════════════════════════

class EmailConfig:
    def __init__(self, config_file):
        self.from_addr = None
        self.to_addr   = None
        self.load(config_file)

    def load(self, config_file):
        if not os.path.exists(config_file):
            raise FileNotFoundError(f"Config missing: {config_file}")
        with open(config_file, "r") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#"):
                    continue
                if "=" in line:
                    key, value = line.split("=", 1)
                    key   = key.strip()
                    value = value.strip().strip('"').strip("'")
                    if key == "EMAIL_FROM":
                        self.from_addr = value
                    elif key == "EMAIL_TO":
                        self.to_addr = value
        if not self.from_addr or not self.to_addr:
            raise ValueError("Incomplete email config")


# ═══════════════════════════════════════════════════════════════
#  EMAIL SENDER
# ═══════════════════════════════════════════════════════════════

class EmailSender:
    def __init__(self, config):
        self.config = config

    def _get_icon(self, priority):
        p = str(priority).lower()
        if p in ('high', 'critical'):
            return "●"
        elif p == 'medium':
            return "⚠"
        return "ℹ"

    def _state_styles(self, task_state):
        return {
            'pending':  ('#2a3830', '#607868', '#607868'),
            'due':      ('#3b2800', '#fbbf24', '#fbbf24'),
            'overdue':  ('#3b0d0d', '#f87171', '#f87171'),
            'critical': ('#3b0d0d', '#f87171', '#f87171'),
        }.get(task_state.lower(), ('#3b2800', '#fbbf24', '#fbbf24'))

    def _build_email(self, task_name, task_state, next_due, interval_days, last_done, priority):
        icon = self._get_icon(priority)
        badge_bg, dot_color, badge_text = self._state_styles(task_state)
        now = datetime.now(timezone.utc).strftime('%Y-%m-%d %H:%M:%S UTC')

        bg        = '#0e1210'
        surface   = '#161c18'
        surface2  = '#1e2822'
        border    = '#2a3830'
        green     = '#4ade80'
        green_dim = '#2d6b45'
        text      = '#d4e4d8'
        text_dim  = '#607868'

        headers = (
            f"Subject: [ESP-Botanic] Task Due: {task_name}\r\n"
            f"From: {self.config.from_addr}\r\n"
            f"To: {self.config.to_addr}\r\n"
            f"MIME-Version: 1.0\r\n"
            f"Content-Type: text/html; charset=UTF-8\r\n"
            f"\r\n"
        )

        body = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP-Botanic Task Notification</title>
<style>
* {{ box-sizing: border-box; margin: 0; padding: 0; }}
body {{ background: {bg}; color: {text}; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Arial, sans-serif; font-weight: 300; line-height: 1.6; }}
.container {{ max-width: 600px; margin: 0 auto; background: {surface}; border: 1px solid {border}; }}
.header {{ background: {surface2}; border-bottom: 1px solid {border}; padding: 1.25rem 2rem; }}
.header h1 {{ font-family: 'Courier New', monospace; font-size: 0.95rem; font-weight: 600; color: {green}; letter-spacing: 0.08em; margin: 0; display: inline; }}
.header .icon {{ font-size: 1.1rem; margin-right: 0.6rem; }}
.content {{ padding: 2rem; }}
.content h2 {{ font-size: 1.3rem; font-weight: 600; color: {text}; margin-bottom: 0.5rem; }}
.content p {{ margin: 0.5rem 0; color: {text_dim}; font-size: 0.9rem; }}
.task-card {{ background: {surface2}; border: 1px solid {border}; padding: 1.5rem; margin: 1.5rem 0; }}
.task-card-label {{ font-family: 'Courier New', monospace; font-size: 0.68rem; letter-spacing: 0.12em; color: {text_dim}; text-transform: uppercase; margin-bottom: 0.75rem; }}
.task-card-value {{ font-family: 'Courier New', monospace; font-size: 1.8rem; font-weight: 600; color: {text}; margin-bottom: 1rem; }}
.task-detail {{ padding: 0.6rem 0; border-bottom: 1px solid {border}; font-size: 0.85rem; }}
.task-detail:last-child {{ border-bottom: none; }}
.task-detail-label {{ font-family: 'Courier New', monospace; font-size: 0.72rem; text-transform: uppercase; letter-spacing: 0.08em; color: {text_dim}; display: block; margin-bottom: 0.2rem; }}
.task-detail-value {{ font-family: 'Courier New', monospace; font-weight: 600; color: {text}; }}
.state-badge {{ display: inline-block; font-family: 'Courier New', monospace; font-size: 0.72rem; font-weight: 600; padding: 0.35rem 0.75rem; letter-spacing: 0.08em; text-transform: uppercase; }}
.cta-button {{ display: inline-block; background: {green_dim}; color: {green}; padding: 0.75rem 1.5rem; text-decoration: none; font-family: 'Courier New', monospace; font-size: 0.85rem; font-weight: 600; letter-spacing: 0.08em; text-transform: uppercase; border: 1px solid {green_dim}; }}
footer {{ background: {surface2}; border-top: 1px solid {border}; padding: 1.5rem 2rem; text-align: center; font-size: 0.75rem; color: {text_dim}; font-family: 'Courier New', monospace; }}
footer a {{ color: {green_dim}; text-decoration: none; }}
</style>
</head>
<body>
<div class="container">
  <div class="header">
    <span class="icon">&#9650;</span>
    <h1>ESP-BOTANIC</h1>
  </div>
  <div class="content">
    <h2>Task Due Reminder</h2>
    <p>A recurring maintenance task is now due.</p>
    <div class="task-card">
      <div class="task-card-label">Task</div>
      <div class="task-card-value">{task_name}</div>
      <div class="task-detail">
        <span class="task-detail-label">Status</span>
        <span class="task-detail-value">
          <span style="display:inline-block;width:8px;height:8px;border-radius:50%;background:{dot_color};box-shadow:0 0 5px {dot_color};margin-right:0.4rem;vertical-align:middle;"></span>
          <span class="state-badge" style="background:{badge_bg};color:{badge_text};">{task_state.upper()}</span>
        </span>
      </div>
      <div class="task-detail">
        <span class="task-detail-label">Next Due</span>
        <span class="task-detail-value">{next_due}</span>
      </div>
      <div class="task-detail">
        <span class="task-detail-label">Repeat Every</span>
        <span class="task-detail-value">{interval_days}</span>
      </div>
      <div class="task-detail">
        <span class="task-detail-label">Last Completed</span>
        <span class="task-detail-value">{last_done}</span>
      </div>
      <div class="task-detail">
        <span class="task-detail-label">Priority</span>
        <span class="task-detail-value">{priority.upper()}</span>
      </div>
    </div>
    <p style="text-align:center;margin-top:1.5rem;">
      <a href="http://gh.morrihub.uk/tasks" class="cta-button">View in Dashboard &#8594;</a>
    </p>
    <p style="margin-top:2rem;padding-top:1.5rem;border-top:1px solid {border};color:{text_dim};font-size:0.8rem;">
      Notification sent at {now}
    </p>
  </div>
  <footer>
    <p>ESP-Botanic Greenhouse Automation System</p>
    <p><a href="http://gh.morrihub.uk">Greenhouse Dashboard</a></p>
  </footer>
</div>
</body>
</html>"""

        return headers + body

    def send(self, task_name, task_state, next_due, interval_days, last_done, priority):
        try:
            email_content = self._build_email(
                task_name, task_state, next_due, interval_days, last_done, priority)
            recipients = [a.strip() for a in self.config.to_addr.split(',')]
            for recipient in recipients:
                result = subprocess.run(
                    ["msmtp", recipient],
                    input=email_content,
                    capture_output=True,
                    text=True,
                    timeout=10
                )
                if result.returncode != 0:
                    log.error("msmtp failed for %s: %s", recipient, result.stderr)
                    raise RuntimeError(f"msmtp failed for {recipient}: {result.stderr}")
                log.info("Email sent to: %s", recipient)
            log.info("Email sent for task '%s' to %d recipient(s)", task_name, len(recipients))
            return True
        except subprocess.TimeoutExpired:
            raise RuntimeError("msmtp timeout")
        except Exception as e:
            log.error("Email send error: %s", e)
            raise


# ═══════════════════════════════════════════════════════════════
#  DEDUPLICATION
# ═══════════════════════════════════════════════════════════════

class DeduplicationManager:
    # Windows in seconds per state/priority combination:
    #   due:              7 days  (reminder fired, don't nag until next cycle)
    #   overdue:          3 days  (repeat nudge every 3 days)
    #   overdue+high:     1 day   (daily nudge until done)
    #   critical:         1 day   (same as overdue+high)
    WINDOW_DUE           = 7 * 24 * 3600
    WINDOW_OVERDUE       = 3 * 24 * 3600
    WINDOW_OVERDUE_HIGH  = 1 * 24 * 3600
    WINDOW_CRITICAL      = 1 * 24 * 3600

    @staticmethod
    def _window(task_state, priority='low'):
        state = task_state.lower()
        if state == 'due':
            return DeduplicationManager.WINDOW_DUE
        if state == 'critical':
            return DeduplicationManager.WINDOW_CRITICAL
        if state == 'overdue':
            if priority in ('high', 'critical'):
                return DeduplicationManager.WINDOW_OVERDUE_HIGH
            return DeduplicationManager.WINDOW_OVERDUE
        return DeduplicationManager.WINDOW_DUE  # fallback

    @staticmethod
    def _load():
        if not os.path.exists(HISTORY_FILE):
            return {}
        try:
            with open(HISTORY_FILE, "r") as f:
                fcntl.flock(f, fcntl.LOCK_SH)
                data = json.load(f)
                fcntl.flock(f, fcntl.LOCK_UN)
                return data
        except (json.JSONDecodeError, IOError) as e:
            log.warning("Failed to load dedup history: %s", e)
            return {}

    @staticmethod
    def _save(history):
        try:
            with open(HISTORY_FILE, "w") as f:
                fcntl.flock(f, fcntl.LOCK_EX)
                json.dump(history, f, indent=2)
                fcntl.flock(f, fcntl.LOCK_UN)
        except IOError as e:
            log.error("Failed to save dedup history: %s", e)

    @staticmethod
    def should_send(task_id, task_state='due', priority='low'):
        history = DeduplicationManager._load()
        if task_id not in history:
            return True
        last_sent = history[task_id].get("timestamp", 0)
        age       = datetime.now(timezone.utc).timestamp() - last_sent
        window    = DeduplicationManager._window(task_state, priority)
        if age < window:
            log.info("Task %s (%s/%s) sent %.1fh ago, window %.0fh — skipping",
                     task_id, task_state, priority, age / 3600, window / 3600)
            return False
        return True

    @staticmethod
    def mark_sent(task_id, task_name):
        history = DeduplicationManager._load()
        history[task_id] = {
            "timestamp": datetime.now(timezone.utc).timestamp(),
            "task_name": task_name,
            "last_sent": datetime.now(timezone.utc).isoformat()
        }
        DeduplicationManager._save(history)

    @staticmethod
    def clear(task_id):
        history = DeduplicationManager._load()
        if task_id in history:
            del history[task_id]
            DeduplicationManager._save(history)
            log.info("Cleared dedup history for: %s", task_id)


# ═══════════════════════════════════════════════════════════════
#  VIKUNJA EVENT PARSER  (for webhook email notifications)
# ═══════════════════════════════════════════════════════════════

class VikunjaEvent:
    PRIORITY_MAP = {0:'low', 1:'low', 2:'medium', 3:'medium', 4:'high', 5:'high'}

    def __init__(self, payload):
        self.event_name = payload.get("event_name", "")
        task            = (payload.get("data") or {}).get("task") or {}
        self.task_id    = str(task.get("id", ""))
        self.task_name  = task.get("title", "")
        self.priority   = self.PRIORITY_MAP.get(task.get("priority", 0), "low")
        self.due_str    = _fmt_due(task.get("due_date", ""))
        repeat_secs     = task.get("repeat_after") or task.get("repeatAfter") or 0
        self.repeat_str = f"Every {repeat_secs // 86400} days" if repeat_secs else "Not set"
        self.state      = "overdue" if "overdue" in self.event_name else "due"

    def valid(self):
        return bool(self.task_id and self.task_name)


# ═══════════════════════════════════════════════════════════════
#  HTTP HANDLER
# ═══════════════════════════════════════════════════════════════

class WebhookHandler(BaseHTTPRequestHandler):

    def log_message(self, format, *args):
        log.info("HTTP %s", format % args)

    def _read_json(self):
        length = int(self.headers.get("Content-Length", 0))
        return json.loads(self.rfile.read(length))

    def _send(self, code, data):
        body = json.dumps(data).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", len(body))
        self.end_headers()
        self.wfile.write(body)

    def _send_raw(self, code, body_bytes, content_type="application/json"):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", len(body_bytes))
        self.end_headers()
        self.wfile.write(body_bytes)

    def do_GET(self):

        # ── /tasks  — ESP32 task proxy ────────────────────────
        if self.path == "/tasks":
            try:
                tasks = fetch_esp_tasks()
                body  = json.dumps(tasks).encode("utf-8")
                self._send_raw(200, body)
            except Exception as e:
                log.error("Task proxy failed: %s", e)
                self._send(502, {"error": "vikunja_unavailable", "detail": str(e)})
            return

        # ── /health ───────────────────────────────────────────
        if self.path == "/health":
            self._send(200, {
                "status":    "healthy",
                "service":   "esp-botanic-webhook",
                "timestamp": datetime.now(timezone.utc).isoformat()
            })
            return

        # ── / ─────────────────────────────────────────────────
        if self.path == "/":
            self._send(200, {
                "service":  "esp-botanic-webhook",
                "version":  "3.0.0",
                "endpoints": {
                    "GET  /tasks":           "ESP32 task proxy (filtered, minimal)",
                    "POST /vikunja-webhook": "Vikunja reminder/overdue → email",
                    "POST /send-email":      "Direct email (manual/testing)",
                    "POST /clear-task":      "Clear dedup history for a task",
                    "GET  /health":          "Health check"
                }
            })
            return

        self._send(404, {"error": "not_found"})

    def do_POST(self):
        try:
            payload = self._read_json()
        except (ValueError, json.JSONDecodeError) as e:
            log.error("Bad JSON: %s", e)
            self._send(400, {"error": "invalid_json"})
            return

        # ── /vikunja-webhook ──────────────────────────────────
        if self.path == "/vikunja-webhook":
            event = VikunjaEvent(payload)

            # When a task is marked done, clear dedup so next reminder
            # after it recurs will send a fresh email
            if event.event_name == "task.updated":
                task = (payload.get("data") or {}).get("task") or {}
                if task.get("done") and event.task_id:
                    DeduplicationManager.clear(event.task_id)
                    log.info("Vikunja: task %s marked done — dedup cleared", event.task_id)
                    self._send(200, {"status": "dedup_cleared", "task": event.task_id})
                else:
                    self._send(200, {"status": "ignored", "reason": "event_type_not_actionable"})
                return

            # Only send emails for reminder and overdue events
            ACTIONABLE = {"task.reminder.fired", "task.overdue", "tasks.overdue"}
            if event.event_name not in ACTIONABLE:
                log.info("Vikunja: ignoring event '%s'", event.event_name)
                self._send(200, {"status": "ignored", "reason": "event_type_not_actionable"})
                return

            if not event.valid():
                log.warning("Vikunja webhook: missing task id or title — ignored")
                self._send(200, {"status": "ignored", "reason": "unparseable"})
                return

            log.info("Vikunja: event=%s task=%s (%s)", event.event_name, event.task_id, event.task_name)

            if not DeduplicationManager.should_send(event.task_id, event.state, event.priority):
                self._send(200, {"status": "skipped", "reason": "recently_sent"})
                return

            try:
                EmailSender(self.server.email_config).send(
                    task_name     = event.task_name,
                    task_state    = event.state,
                    next_due      = event.due_str,
                    interval_days = event.repeat_str,
                    last_done     = "See Vikunja",
                    priority      = event.priority
                )
                DeduplicationManager.mark_sent(event.task_id, event.task_name)
                self._send(200, {"status": "sent", "task": event.task_id})
            except Exception as e:
                log.error("Email failed: %s", e)
                self._send(500, {"status": "error", "error": str(e)})
            return

        # ── /send-email ───────────────────────────────────────
        if self.path == "/send-email":
            REQUIRED = ["task_id", "task_name", "task_state",
                        "next_due", "interval_days", "last_done", "priority"]
            missing = [f for f in REQUIRED if f not in payload]
            if missing:
                self._send(400, {"error": f"Missing fields: {missing}"})
                return

            task_id = payload["task_id"]
            state   = payload["task_state"]

            if not DeduplicationManager.should_send(task_id, state):
                self._send(200, {"status": "skipped", "reason": "recently_sent"})
                return

            try:
                EmailSender(self.server.email_config).send(
                    task_name     = payload["task_name"],
                    task_state    = state,
                    next_due      = payload["next_due"],
                    interval_days = payload["interval_days"],
                    last_done     = payload["last_done"],
                    priority      = payload["priority"]
                )
                DeduplicationManager.mark_sent(task_id, payload["task_name"])
                self._send(200, {"status": "sent", "code": 0})
            except Exception as e:
                log.error("Email failed: %s", e)
                self._send(500, {"status": "error", "error": str(e)})
            return

        # ── /clear-task ───────────────────────────────────────
        if self.path == "/clear-task":
            task_id = payload.get("task_id")
            if not task_id:
                self._send(400, {"error": "task_id required"})
                return
            DeduplicationManager.clear(str(task_id))
            self._send(200, {"status": "cleared", "task_id": task_id})
            return

        self._send(404, {"error": "not_found"})


# ═══════════════════════════════════════════════════════════════
#  SERVER
# ═══════════════════════════════════════════════════════════════

class WebhookServer(HTTPServer):
    def __init__(self, host_port, handler_class, email_config):
        super().__init__(host_port, handler_class)
        self.email_config = email_config


def main():
    try:
        config = EmailConfig(CONFIG_FILE)
    except Exception as e:
        log.error("Config load failed: %s", e)
        return 1

    if not VIKUNJA_TOKEN:
        log.warning("VIKUNJA_TOKEN not set — GET /tasks will fail")

    log.info("Starting ESP-Botanic Webhook Server on 0.0.0.0:%d", PORT)
    log.info("Email: %s → %s", config.from_addr, config.to_addr)
    log.info("Vikunja proxy: %s project %d", VIKUNJA_URL, VIKUNJA_PROJECT_ID)

    try:
        server = WebhookServer(("0.0.0.0", PORT), WebhookHandler, config)
        log.info("Ready.")
        server.serve_forever()
    except KeyboardInterrupt:
        log.info("Stopped.")
        return 0
    except Exception as e:
        log.error("Server error: %s", e)
        return 1


if __name__ == "__main__":
    exit(main())