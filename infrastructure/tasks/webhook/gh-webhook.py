#!/usr/bin/env python3
"""
ESP-Botanic Email Webhook Receiver
Listens on 0.0.0.0:8766 (or custom port)
Receives task notifications from Node-RED via JSON POST
Manages deduplication, sends emails via msmtp
"""

import json
import logging
import os
import fcntl
import subprocess
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT = int(os.getenv("ESP_WEBHOOK_PORT", 8766))
LOG_FILE = "/home/tyler/log/gh-webhook-receiver.log"
CONFIG_FILE = "/home/tyler/repo/sysadmin/control/config/gh-email.conf"
HISTORY_FILE = "/tmp/esp-botanic-email-history.json"

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(message)s",
    handlers=[
        logging.FileHandler(LOG_FILE),
        logging.StreamHandler()
    ]
)
log = logging.getLogger(__name__)


class EmailConfig:
    """Load email configuration from file"""
    
    def __init__(self, config_file):
        self.from_addr = None
        self.to_addr = None
        self.load(config_file)
    
    def load(self, config_file):
        if not os.path.exists(config_file):
            log.error("Config file not found: %s", config_file)
            raise FileNotFoundError(f"Config missing: {config_file}")
        
        try:
            with open(config_file, "r") as f:
                for line in f:
                    line = line.strip()
                    if not line or line.startswith("#"):
                        continue
                    if "=" in line:
                        key, value = line.split("=", 1)
                        key = key.strip()
                        value = value.strip().strip('"').strip("'")
                        if key == "EMAIL_FROM":
                            self.from_addr = value
                        elif key == "EMAIL_TO":
                            self.to_addr = value
        except Exception as e:
            log.error("Failed to load config: %s", e)
            raise
        
        if not self.from_addr or not self.to_addr:
            log.error("Config missing EMAIL_FROM or EMAIL_TO")
            raise ValueError("Incomplete email config")


class EmailSender:
    """Handles email composition and sending with proper variable substitution"""

    def __init__(self, config):
        self.config = config
    
    def _get_icon(self, priority):
        """Determine icon based on priority"""
        priority_lower = str(priority).lower()
        if priority_lower in ('high', 'critical'):
            return "●"
        elif priority_lower == 'medium':
            return "⚠"
        else:
            return "ℹ"
    
    def _build_email(self, task_name, task_state, next_due, interval_days, last_done, priority):
        icon = self._get_icon(priority)
        now = datetime.now(timezone.utc).strftime('%Y-%m-%d %H:%M:%S UTC')

        state_css = task_state.lower()
        STATE_STYLES = {
            'pending':  ('#2a3830', '#607868'),
            'due':      ('#3b2800', '#fbbf24'),
            'overdue':  ('#3b0d0d', '#f87171'),
            'critical': ('#3b0d0d', '#f87171'),
        }
        STATE_TEXT_COLOR = {
            'pending':  '#607868',
            'due':      '#fbbf24',
            'overdue':  '#f87171',
            'critical': '#f87171',
        }
        badge_bg, dot_color = STATE_STYLES.get(state_css, STATE_STYLES['due'])
        badge_text = STATE_TEXT_COLOR.get(state_css, '#fbbf24')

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
    @import url('https://fonts.googleapis.com/css2?family=IBM+Plex+Mono:wght@400;600&family=IBM+Plex+Sans:wght@300;400;600&display=swap');
    * {{ box-sizing: border-box; margin: 0; padding: 0; }}
    body {{ background: #0e1210; color: #d4e4d8; font-family: 'IBM Plex Sans', sans-serif; font-weight: 300; line-height: 1.6; }}
    .container {{ max-width: 600px; margin: 0 auto; background: #161c18; border: 1px solid #2a3830; }}
    .header {{ background: #1e2822; border-bottom: 1px solid #2a3830; padding: 1.25rem 2rem; }}
    .header h1 {{ font-family: 'IBM Plex Mono', monospace; font-size: 0.95rem; font-weight: 600; color: #4ade80; letter-spacing: 0.08em; margin: 0; display: inline; }}
    .header .icon {{ font-size: 1.1rem; margin-right: 0.6rem; }}
    .content {{ padding: 2rem; }}
    .content h2 {{ font-size: 1.3rem; font-weight: 600; color: #d4e4d8; margin-bottom: 0.5rem; }}
    .content p {{ margin: 0.5rem 0; color: #607868; font-size: 0.9rem; }}
    .task-card {{ background: #1e2822; border: 1px solid #2a3830; padding: 1.5rem; margin: 1.5rem 0; }}
    .task-card-label {{ font-family: 'IBM Plex Mono', monospace; font-size: 0.68rem; letter-spacing: 0.12em; color: #607868; text-transform: uppercase; margin-bottom: 0.75rem; }}
    .task-card-value {{ font-family: 'IBM Plex Mono', monospace; font-size: 1.8rem; font-weight: 600; color: #d4e4d8; margin-bottom: 1rem; }}
    .task-detail {{ padding: 0.6rem 0; border-bottom: 1px solid #2a3830; font-size: 0.85rem; }}
    .task-detail:last-child {{ border-bottom: none; }}
    .task-detail-label {{ font-family: 'IBM Plex Mono', monospace; font-size: 0.72rem; text-transform: uppercase; letter-spacing: 0.08em; color: #607868; display: block; margin-bottom: 0.2rem; }}
    .task-detail-value {{ font-family: 'IBM Plex Mono', monospace; font-weight: 600; color: #d4e4d8; }}
    .state-badge {{ display: inline-block; font-family: 'IBM Plex Mono', monospace; font-size: 0.72rem; font-weight: 600; padding: 0.35rem 0.75rem; letter-spacing: 0.08em; text-transform: uppercase; }}
    .cta-button {{ display: inline-block; background: #2d6b45; color: #4ade80; padding: 0.75rem 1.5rem; text-decoration: none; font-family: 'IBM Plex Mono', monospace; font-size: 0.85rem; font-weight: 600; letter-spacing: 0.08em; text-transform: uppercase; border: 1px solid #2d6b45; }}
    footer {{ background: #1e2822; border-top: 1px solid #2a3830; padding: 1.5rem 2rem; text-align: center; font-size: 0.75rem; color: #607868; font-family: 'IBM Plex Mono', monospace; }}
    footer a {{ color: #2d6b45; text-decoration: none; }}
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
        <span class="task-detail-value">{interval_days} days</span>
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
    <p style="margin-top:2rem;padding-top:1.5rem;border-top:1px solid #2a3830;color:#607868;font-size:0.8rem;">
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
        """Generate email and send via msmtp to all configured recipients"""
        
        try:
            email_content = self._build_email(
                task_name,
                task_state,
                next_due,
                interval_days,
                last_done,
                priority
            )

            recipients = [
                addr.strip()
                for addr in self.config.to_addr.split(",")
                if addr.strip()
            ]

            if not recipients:
                raise RuntimeError("No email recipients configured")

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
                    raise RuntimeError(f"Email send to {recipient} failed: {result.stderr}")

                log.info("Email sent to: %s", recipient)

            log.info(
                "Email sent successfully for task: %s to %d recipient(s)",
                task_name,
                len(recipients)
            )
            return True
            
        except subprocess.TimeoutExpired:
            log.error("Email send timeout for task: %s", task_name)
            raise RuntimeError("Email send timeout")
        except Exception as e:
            log.error("Unexpected error sending email: %s", e)
            raise


class DeduplicationManager:
    """Manages 7-day email deduplication history"""
    
    DEDUP_WINDOW = {
    'due':      7 * 24 * 60 * 60,   # 7 days
    'overdue':  2 * 24 * 60 * 60,   # 2 days
    'critical': 12 * 60 * 60,        # 12 hours
    }
    
    @staticmethod
    def load_history():
        if not os.path.exists(HISTORY_FILE):
            return {}
        
        try:
            with open(HISTORY_FILE, "r") as f:
                fcntl.flock(f, fcntl.LOCK_SH)
                history = json.load(f)
                fcntl.flock(f, fcntl.LOCK_UN)
                return history
        except (json.JSONDecodeError, IOError) as e:
            log.warning("Failed to load history: %s", e)
            return {}
    
    @staticmethod
    def save_history(history):
        try:
            with open(HISTORY_FILE, "w") as f:
                fcntl.flock(f, fcntl.LOCK_EX)
                json.dump(history, f, indent=2)
                fcntl.flock(f, fcntl.LOCK_UN)
        except IOError as e:
            log.error("Failed to save history: %s", e)
    
    @staticmethod
    def should_send(task_id, task_state='due'):
        history = DeduplicationManager.load_history()
        if task_id not in history:
            return True

        last_sent = history[task_id].get("timestamp", 0)
        now = datetime.now(timezone.utc).timestamp()
        age = now - last_sent

        window = DeduplicationManager.DEDUP_WINDOW.get(task_state.lower(),
                DeduplicationManager.DEDUP_WINDOW['due'])

        if age < window:
            log.info("Task %s (%s) already sent %.1fh ago, skipping",
                    task_id, task_state, age / 3600)
            return False
        return True
    
    @staticmethod
    def mark_sent(task_id, task_name):
        """Record that email was sent for this task"""
        history = DeduplicationManager.load_history()
        history[task_id] = {
            "timestamp": datetime.now(timezone.utc).timestamp(),
            "task_name": task_name,
            "last_sent": datetime.now(timezone.utc).isoformat()
        }
        DeduplicationManager.save_history(history)

    @staticmethod
    def clear(task_id):
        """Call when a task is marked done"""
        history = DeduplicationManager.load_history()
        if task_id in history:
            del history[task_id]
            DeduplicationManager.save_history(history)
            log.info("Cleared dedup history for task: %s", task_id)


class RequestValidator:
    """Validates incoming email requests"""
    
    REQUIRED_FIELDS = ["task_id", "task_name", "task_state", "next_due", 
                       "interval_days", "last_done", "priority"]
    
    @staticmethod
    def validate(payload):
        """Validate request has all required fields"""
        if not isinstance(payload, dict):
            raise ValueError("Payload must be JSON object")
        
        missing = [f for f in RequestValidator.REQUIRED_FIELDS if f not in payload]
        if missing:
            raise ValueError(f"Missing required fields: {missing}")
        
        # Validate field types/values
        if not isinstance(payload["task_id"], str) or not payload["task_id"]:
            raise ValueError("task_id must be non-empty string")
        
        if not isinstance(payload["task_name"], str) or not payload["task_name"]:
            raise ValueError("task_name must be non-empty string")
        
        if payload["task_state"] not in ["pending", "due", "overdue", "critical"]:
            raise ValueError(f"Invalid task_state: {payload['task_state']}")
        
        return True


class EmailWebhookHandler(BaseHTTPRequestHandler):
    """HTTP request handler for email webhook"""
    
    def log_message(self, format, *args):
        """Override to use custom logger"""
        log.info("HTTP %s", format % args)
    
    def do_POST(self):
        # Read body first (shared by both endpoints)
        try:
            content_length = int(self.headers.get("Content-Length", 0))
            body = self.rfile.read(content_length)
            payload = json.loads(body)
        except (ValueError, json.JSONDecodeError) as e:
            log.error("Invalid request: %s", e)
            self.send_error(400, "Invalid JSON")
            return

        if self.path == "/clear-task":
            task_id = payload.get("task_id")
            if not task_id:
                self.send_json_response(400, {"error": "task_id required"})
                return
            DeduplicationManager.clear(task_id)
            self.send_json_response(200, {"status": "cleared", "task_id": task_id})
            return

        if self.path == "/send-email":
            try:
                RequestValidator.validate(payload)
            except ValueError as e:
                log.error("Validation failed: %s", e)
                self.send_json_response(400, {"error": str(e)})
                return

            task_id = payload["task_id"]
            task_name = payload["task_name"]

            if not DeduplicationManager.should_send(task_id, payload["task_state"]):
                self.send_json_response(200, {
                    "status": "skipped",
                    "reason": "recently_sent",
                    "message": f"Task {task_id} already emailed in last 7 days"
                })
                return

            try:
                sender = EmailSender(self.server.email_config)
                sender.send(
                    task_name=task_name,
                    task_state=payload["task_state"],
                    next_due=payload["next_due"],
                    interval_days=payload["interval_days"],
                    last_done=payload["last_done"],
                    priority=payload["priority"]
                )
                DeduplicationManager.mark_sent(task_id, task_name)
                self.send_json_response(200, {
                    "status": "sent",
                    "code": 0,
                    "message": f"Email sent for task: {task_name}"
                })
            except Exception as e:
                log.error("Failed to send email: %s", e)
                self.send_json_response(500, {
                    "status": "error",
                    "code": 500,
                    "error": str(e)
                })
            return

        self.send_response(404)
        self.end_headers()
    
    def do_GET(self):
        """Handle GET requests for health check"""
        if self.path == "/health":
            self.send_json_response(200, {
                "status": "healthy",
                "service": "esp-botanic-webhook",
                "timestamp": datetime.now(timezone.utc).isoformat()
            })
        elif self.path == "/":
            self.send_json_response(200, {
                "service": "esp-botanic-webhook",
                "version": "1.0.0",
                "endpoints": {
                    "POST /send-email": "Send task notification email",
                    "GET /health": "Health check"
                }
            })
        else:
            self.send_response(404)
            self.end_headers()
    
    def send_json_response(self, status_code, data):
        """Send JSON response"""
        response_body = json.dumps(data).encode("utf-8")
        self.send_response(status_code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", len(response_body))
        self.end_headers()
        self.wfile.write(response_body)


class EmailWebhookServer(HTTPServer):
    """Custom HTTP server with email config"""
    
    def __init__(self, host_port, handler_class, email_config):
        super().__init__(host_port, handler_class)
        self.email_config = email_config


def main():
    """Start the webhook server"""
    
    # Load email configuration
    try:
        config = EmailConfig(CONFIG_FILE)
    except Exception as e:
        log.error("Failed to load configuration: %s", e)
        return 1
    
    log.info("Starting ESP-Botanic Email Webhook Server on 0.0.0.0:%d", PORT)
    log.info("Email from: %s, to: %s", config.from_addr, config.to_addr)
    
    try:
        server = EmailWebhookServer(("0.0.0.0", PORT), EmailWebhookHandler, config)
        log.info("Server ready. Listening for POST /send-email requests...")
        server.serve_forever()
    except KeyboardInterrupt:
        log.info("Server stopped.")
        return 0
    except Exception as e:
        log.error("Server error: %s", e)
        return 1


if __name__ == "__main__":
    exit(main())