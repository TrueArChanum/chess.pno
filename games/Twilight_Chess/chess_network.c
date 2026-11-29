
// chess_network.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_network.h"

//#include "kprintf.h"

#include "libc_compat.h"

/*
TODO harden Security too!
Internet / LAN
     |
     v
 TCP/IP
     |
     v
 Chess network code
     |
     v
 packet parser
     |
     v
 chess game

That's much smaller than a normal OS exposing SSH, HTTP, SMB, DNS, Bluetooth, USB networking, etc.

But the network code itself becomes an untrusted input boundary.

For example, your current packet format says:

typedef struct {
    uint8_t type;
    uint16_t size;
} NetPacketHeader;

A remote machine controls both:

type
size
payload

So your kernel has to assume every single byte is malicious.

PREVENT: Buffer overflows; Malformed chess moves (chess engine must validate the actual move); Integer/size weirdness -> fixed-size buffers and zero dynamic allocation in the packet path.
Denial of service. Prevent memory corruption bug in the network parser -> potentially a kernel compromise.

                    NETWORK
                       │
                       ▼
              ┌─────────────────┐
              │ TCP/IP stack    │
              └────────┬────────┘
                       │
                       ▼
              ┌─────────────────┐
              │ Chess protocol  │
              │                 │
              │ size validation │
              │ type validation │
              │ state validation│
              └────────┬────────┘
                       │
                       ▼
              ┌─────────────────┐
              │ Chess engine    │
              │                 │
              │ legal moves     │
              │ turn checking   │
              │ game state      │
              └─────────────────┘

I'd strongly consider making the packet header a fixed-width wire format rather than relying on the C struct layout:

typedef struct {
    uint8_t  type;
    uint16_t size;
} NetPacketHeader;

It currently happens to look simple, but C struct padding/alignment and byte order are things you don't want your network protocol accidentally depending upon.

Define the wire representation explicitly.

For example, conceptually:

byte 0     packet type
bytes 1-2  payload length, network byte order

Then explicitly encode/decode it.
*/


/*
 * Kernel stub implementation.
 *
 * Networking does not exist in the kernel yet.
 *
 * The API is intentionally kept alive so the chess networking
 * code can already be integrated and compiled.
 */


void chessnet_make_nonblocking(int fd)
{
    /*
     * TODO:
     * Implement once kernel networking exists.
     */
    (void)fd;
}


ChessNetConnection* chessnet_host(int port)
{
    /*
     * TODO: kernel networking.
     */
    (void)port;

    //kprintf("CHESSNET: host() stub\n");

    return NULL;
}


ChessNetConnection* chessnet_connect(
    const char* ip,
    int port)
{
    /*
     * TODO: kernel networking.
     */
    (void)ip;
    (void)port;

    //kprintf("CHESSNET: connect() stub\n");

    return NULL;
}


void chessnet_close(
    ChessNetConnection* conn)
{
    if (!conn)
        return;

    /*
     * Stub connection only.
     *
     * No socket exists yet.
     */
    //kfree(conn);
}


bool chessnet_send(
    ChessNetConnection* conn,
    const void* data,
    int size)
{
    (void)conn;
    (void)data;
    (void)size;

    /*
     * Networking unavailable.
     */
    return false;
}


int chessnet_recv(
    ChessNetConnection* conn,
    void* buffer,
    int max_size)
{
    (void)conn;
    (void)buffer;
    (void)max_size;

    /*
     * No network data available.
     */
    return 0;
}


bool chessnet_send_move(
    ChessNetConnection* conn,
    NetMovePacket* move)
{
    (void)conn;
    (void)move;

    /*
     * Networking unavailable.
     */
    return false;
}


bool chessnet_poll_packet(
    ChessNetConnection* conn,
    NetPacketHeader* out_header,
    void* out_payload,
    int max_payload)
{
    (void)conn;
    (void)out_header;
    (void)out_payload;
    (void)max_payload;

    /*
     * No packets available.
     */
    return false;
}


bool chessnet_is_connected(
    ChessNetConnection* conn)
{
    return conn && conn->connected;
}
