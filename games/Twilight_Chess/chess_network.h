
// chess_network.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#ifndef CHESS_NETWORK_H
#define CHESS_NETWORK_H

#include <stdbool.h>
#include <stdint.h>

enum { NET_RECV_BUFFER_SIZE = 4096 };   // 4096 matches a typical OS page size

// Packet Types
typedef enum
{
    NET_PACKET_HELLO   = 1,
    NET_PACKET_MOVE    = 2,
    NET_PACKET_SYNC    = 3,
    NET_PACKET_CHAT    = 4,
    NET_PACKET_GOODBYE = 5

} NetPacketType;

// Move Packet
typedef struct
{
    uint8_t from_x;
    uint8_t from_y;
    uint8_t to_x;
    uint8_t to_y;

} NetMovePacket;

// Generic Packet Header
typedef struct
{
    uint8_t type;
    uint16_t size;   // payload size

} NetPacketHeader;

typedef struct
{
    int  socket_fd;     // connected socket
    int  listen_fd;     // listening socket (host only)
    bool connected;
    bool is_server;

    bool js_reported_close; // for Grace period

    // TCP stream receive buffer
    uint8_t recv_buf[NET_RECV_BUFFER_SIZE];
    int     recv_size;  // how many bytes currently stored in recv_buf

} ChessNetConnection;

// API

// Server
ChessNetConnection* chessnet_host(int port);

// Client
ChessNetConnection* chessnet_connect(const char* ip, int port);

// Close
void chessnet_close(ChessNetConnection* conn);

// Send raw data
bool chessnet_send(ChessNetConnection* conn, const void* data, int size);

// Receive raw data (non-blocking)
int chessnet_recv(ChessNetConnection* conn, void* buffer, int max_size);

// High-level helpers
bool chessnet_send_move(ChessNetConnection* conn, NetMovePacket* move);
bool chessnet_poll_packet(ChessNetConnection* conn, NetPacketHeader* out_header, void* out_payload, int max_payload);

// Utility
bool chessnet_is_connected(ChessNetConnection* conn);

// Getter
void chessnet_make_nonblocking(int fd);

#endif
