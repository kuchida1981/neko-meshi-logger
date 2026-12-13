#include "webhook_client.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found; falling back to secrets.example.h"
#include "secrets.example.h"
#endif

int webhook_post(const char* json_body, uint32_t timeout_ms) {
    NetworkClientSecure client;
    // Verify the server certificate (never setInsecure()).
    client.useBuiltinCACertBundle();
    client.setTimeout(timeout_ms / 1000 > 0 ? timeout_ms / 1000 : 1);

    HTTPClient http;
    http.setConnectTimeout(timeout_ms);
    http.setTimeout(timeout_ms);
    if (!http.begin(client, WEBHOOK_URL)) {
        return -1;
    }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-api-key", WEBHOOK_API_KEY);

    const int status = http.POST(String(json_body));
    http.end();
    return status;
}
