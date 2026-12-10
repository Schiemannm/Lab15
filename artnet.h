/**********************************************
* Filename:    artnet.h
* Description: Lab 15 - send DMX data over the network using Art-Net.Art-Net carries DMX512 universes inside UDP packets on
*              port 6454. This module opens the UDP socket and builds and
*              sends ArtDmx packets (one packet = one 512-channel universe).
* Author:      Matthew Schiemann
***********************************************/
#ifndef ARTNET_H
#define ARTNET_H

#include <stdint.h>
#include <netinet/in.h>

#define ARTNET_PORT   6454   // standard Art-Net UDP port
#define DMX_CHANNELS  512    // channels in one DMX universe

// Everything needed to talk to one Art-Net node
typedef struct {
    int sock;                    // UDP socket
    struct sockaddr_in dest;     // node's IP address and port
    int universe;                // Art-Net universe number (0-32767)
    uint8_t sequence;            // packet counter, 1-255
} artnet_t;

int  artnet_open(artnet_t *an, const char *ip, int universe);
int  artnet_send(artnet_t *an, const uint8_t levels[DMX_CHANNELS]);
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