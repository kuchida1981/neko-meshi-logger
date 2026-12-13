#pragma once

// Copy this file to include/secrets.h and fill in your 2.4GHz Wi-Fi credentials
// and the n8n webhook (full HTTPS URL and the x-api-key value).
// include/secrets.h is ignored by git.

constexpr const char* WIFI_SSID = "your-2.4ghz-ssid";
constexpr const char* WIFI_PASSWORD = "your-wifi-password";

// Full URL of the n8n webhook, e.g. https://<your-n8n-host>/webhook/cat-feeding
constexpr const char* WEBHOOK_URL = "https://n8n.example.com/webhook/cat-feeding";
// Value sent in the x-api-key header.
constexpr const char* WEBHOOK_API_KEY = "your-api-key";
