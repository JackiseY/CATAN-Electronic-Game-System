#pragma once
#include <stdbool.h>
#include <string.h>

// Shared by the physical UART receive task and headless UI integration tests.
// The UI validates message contents and rejects stale TEST session identities.
static inline bool catan_uart_is_ui_message(const char *line)
{
    if (!line) return false;
    return strcmp(line, "WROOM:READY") == 0 ||
           strncmp(line, "BOARDV1:", 8) == 0 ||
           strncmp(line, "UID:", 4) == 0 ||
           strncmp(line, "TEST:", 5) == 0 ||
           strncmp(line, "SAVE:", 5) == 0 ||
           strncmp(line, "LOAD:", 5) == 0 ||
           strcmp(line, "NFC:OFFLINE") == 0 ||
           strcmp(line, "NFC:READY") == 0 ||
           strcmp(line, "NFC:UNKNOWN") == 0 ||
           strcmp(line, "SD:CHECKING") == 0 ||
           strcmp(line, "SD:READY") == 0 ||
           strcmp(line, "SD:ERROR") == 0;
}
