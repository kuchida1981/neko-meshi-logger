#include "webhook_client.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found; falling back to secrets.example.h"
#include "secrets.example.h"
#endif

WebhookClient::WebhookClient() {
    // Verify the server certificate (never setInsecure()).
    client_.useBuiltinCACertBundle();
    http_.setReuse(true);
}

int WebhookClient::post(const char* json_body, uint32_t timeout_ms) {
    client_.setTimeout(timeout_ms / 1000 > 0 ? timeout_ms / 1000 : 1);
    http_.setConnectTimeout(timeout_ms);
    http_.setTimeout(timeout_ms);
    if (!http_.begin(client_, WEBHOOK_URL)) {
        return -1;
    }
    http_.addHeader("Content-Type", "application/json");
    http_.addHeader("x-api-key", WEBHOOK_API_KEY);

    const int status = http_.POST(String(json_body));
    http_.end();  // with setReuse(true) the TCP/TLS connection stays open
    return status;
}

void WebhookClient::stop() {
    client_.stop();
}
