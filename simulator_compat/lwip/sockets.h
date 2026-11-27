#pragma once

// The native simulator builds the device web server against the host socket
// API. ESP-IDF exposes these declarations through lwip/sockets.h.
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
