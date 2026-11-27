#pragma once

// The native simulator does not create ESP-IDF netif handles.
struct esp_netif_t;
static inline esp_netif_t* esp_netif_get_handle_from_ifkey(const char* ifkey) {
  (void)ifkey;
  return nullptr;
}
