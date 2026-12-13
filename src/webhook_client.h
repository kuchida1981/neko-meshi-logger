#pragma once

#include <cstdint>

// Result codes returned by webhook_post() besides real HTTP statuses (> 0).
// HTTPClient reports transport failures as negative values; they are passed through.

// POSTs a JSON body to WEBHOOK_URL over HTTPS with the x-api-key header.
// The server certificate is verified against the built-in Mozilla CA bundle;
// nothing is sent when verification fails.
// Wi-Fi must already be connected. Returns the HTTP status, or a negative
// value when the request could not be completed (connection, TLS, timeout).
int webhook_post(const char* json_body, uint32_t timeout_ms);
