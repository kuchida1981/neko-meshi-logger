#include "webhook_client.h"

#include <algorithm>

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
    // Bound the TLS handshake (default 120 s); the argument is in seconds.
    client_.setHandshakeTimeout(std::max<uint32_t>(1, (timeout_ms + 999) / 1000));
    http_.setConnectTimeout(timeout_ms);
    http_.setTimeout(timeout_ms);
    if (!http_.begin(client_, WEBHOOK_URL)) {
        return -1;
    }
    http_.addHeader("Content-Type", "application/json");
    http_.addHeader("x-api-key", WEBHOOK_API_KEY);

    const int status = http_.POST(String(json_body));
    if (status > 0) {
        // Consume the response body so the reused connection starts the next
        // response cleanly. An unknown (chunked) or oversized body is not
        // drained; the connection is closed instead of reused.
        constexpr int kMaxDrainBytes = 2048;
        const int size = http_.getSize();
        if (size > kMaxDrainBytes || size < 0) {
            client_.stop();
        } else if (size > 0) {
            http_.getString();  // reads Content-Length bytes, bounded by the timeout
        }
    }
    http_.end();  // with setReuse(true) the TCP/TLS connection stays open
    return status;
}

void WebhookClient::stop() {
    client_.stop();
}
