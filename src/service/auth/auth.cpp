#include "auth.h"
#include "secrets.h"

#ifndef ADMIN_USER
#error "ADMIN_USER is not defined. Copy secrets.example.h to secrets.h."
#endif

#ifndef ADMIN_PASS
#error "ADMIN_PASS is not defined. Copy secrets.example.h to secrets.h."
#endif

#ifndef TASK_USER
#error "TASK_USER is not defined. Copy secrets.example.h to secrets.h."
#endif

#ifndef TASK_PASS
#error "TASK_PASS is not defined. Copy secrets.example.h to secrets.h."
#endif

bool requireAdmin(AsyncWebServerRequest *req) {
  if (req->authenticate(ADMIN_USER, ADMIN_PASS)) {
    return true;
  }

  req->requestAuthentication();
  return false;
}

bool requireTaskAccess(AsyncWebServerRequest *req) {
  if (req->authenticate(ADMIN_USER, ADMIN_PASS)) {
    return true;
  }

  if (req->authenticate(TASK_USER, TASK_PASS)) {
    return true;
  }

  req->requestAuthentication();
  return false;
}
