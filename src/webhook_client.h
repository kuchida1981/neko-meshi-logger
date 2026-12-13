#pragma once

#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include <cstdint>

// POSTs JSON bodies to WEBHOOK_URL over HTTPS with the x-api-key header.
// The server certificate is verified against the built-in Mozilla CA bundle;
// nothing is sent when verification fails. One instance keeps the TLS
// connection open between posts, so a batch pays for one handshake.
// Wi-Fi must already be connected.
class WebhookClient {
public:
    WebhookClient();

    // Returns the HTTP status, or a negative value when the request could not
    // be completed (connection, TLS verification, timeout).
    int post(const char* json_body, uint32_t timeout_ms);

    // Closes the connection.
    void stop();

private:
    NetworkClientSecure client_;
    HTTPClient http_;
};
