#include "vikunjaClient.h"

char     g_vikunjaLastError[96] = "not fetched yet";
char     g_vikunjaLastHost[48]  = "";
uint16_t g_vikunjaLastPort      = 0;
uint32_t g_vikunjaLastFetchMs   = 0;
uint16_t g_vikunjaLastHttpCode  = 0;
uint16_t g_vikunjaLastBodyLen   = 0;
uint8_t  g_vikunjaLastCount     = 0;

void vikunjaSetError(const char* msg) {
    strlcpy(g_vikunjaLastError, msg, sizeof(g_vikunjaLastError));
}
