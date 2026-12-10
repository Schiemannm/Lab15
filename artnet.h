/**
 * @file artnet.h
 * @brief Art-Net UDP output for DMX512 universes.
 * @details This module defines the Art-Net context and functions for opening a UDP socket, sending ArtDmx packets, and closing the socket. 
 * @attention The ArtDmx packet layout follows the Art-Net specification.
 * @authors Matthew Schiemann, Luke Berry
 * @copyright 2025, Matthew Schiemann and Luke Berry
 * @license MIT License
 */
#ifndef ARTNET_H
#define ARTNET_H

#include <stdint.h>
#include <netinet/in.h>

#define ARTNET_PORT   6454   // standard Art-Net UDP port
#define DMX_CHANNELS  512    // channels in one DMX universe

/**
 * @brief Art-Net context structure.
 * @details This structure holds the UDP socket, destination address, universe number, and sequence counter
 */
typedef struct {
    int sock;                    // UDP socket
    struct sockaddr_in dest;     // node's IP address and port
    int universe;                // Art-Net universe number (0-32767)
    uint8_t sequence;            // packet counter, 1-255
} artnet_t;

/**
 * @brief Open a UDP socket and fill in the node's address.
 * @param an Pointer to the Art-Net context.
 * @param ip The IP address of the Art-Net node.
 * @param universe The DMX universe to send to.
 * @return 0 on success, -1 on failure.
 */
int  artnet_open(artnet_t *an, const char *ip, int universe);
/**
 * @brief Build one ArtDmx packet holding all 512 levels and send it to the node.
 * @param an Pointer to the Art-Net context.
 * @param levels The DMX channel levels to send.
 * @return 0 on success, -1 on failure.
 */
int  artnet_send(artnet_t *an, const uint8_t levels[DMX_CHANNELS]);
/**
 * @brief Close the UDP socket.
 * @param an Pointer to the Art-Net context.
 */
void artnet_close(artnet_t *an);

#endif

/*  ArtDmx packet layout (Art-Net 4 spec)
Bytes	Field	    Value	        Note
0–7	    ID	        "Art-Net\0"	    Every Art-Net packet starts with this
8–9	    OpCode	    0x5000 (ArtDmx)	Little-endian: low byte first
10–11	Version	    14	            Big-endian: high byte first
12	    Sequence	1–255	        Counts up, so the node can tell if packets arrive out of order
13	    Physical	0	            Not used
14–15	Universe	SubUni + Net	The universe split into 8 + 7 bits
16–17	Length	    512	            Big-endian
18–529	Data	    levels	        Channel 1 is byte 18

*/