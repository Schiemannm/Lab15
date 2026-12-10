/**
 * @file artnet.c
 * @brief Art-Net UDP output for DMX512 universes.
 * @details This module opens a UDP socket and builds and sends ArtDmx packets (one packet = one 512-channel universe). 
 *          Art-Net carries DMX512 universes inside UDP packets on
 * @attention This code is based on the Art-Net 4 specification, which can be found at https://art-net.org.uk/Art-Net-Protocol-Reference.pdf.
 * @authors Matthew Schiemann, Luke Berry
 * @copyright 2025, Matthew Schiemann and Luke Berry
 * @license MIT License
 */
/***********************************************/
/*
 * Artnet socket communication code I wrote last year for a different project, and it works fine for this one too.
 * The Art-Net protocol is documented here: https://art-net.org.uk/Art-Net-Protocol-Reference.pdf
 * The ArtDmx packet layout is described in the header file artnet
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include "artnet.h"

#define ARTDMX_HEADER 18     // bytes before the DMX data

/**
 * @brief Create a UDP socket and fill in the node's address.
 * @param an Pointer to the Art-Net context.
 * @param ip The IP address of the Art-Net node.
 * @param universe The DMX universe to send to.
 * @return 0 on success, -1 on failure.
 */
int artnet_open(artnet_t *an, const char *ip, int universe)
{
    memset(an, 0, sizeof(*an));

    // SOCK_DGRAM = UDP: no connection, each packet stands on its own
    an->sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (an->sock < 0) {
        perror("artnet: socket");
        return -1;
    }

    // Allow sending to a broadcast address like 192.168.1.255 too
    int yes = 1;
    setsockopt(an->sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));

    an->dest.sin_family = AF_INET;
    an->dest.sin_port = htons(ARTNET_PORT);
    if (inet_pton(AF_INET, ip, &an->dest.sin_addr) != 1) {
        fprintf(stderr, "artnet: invalid IP address '%s'\n", ip);
        close(an->sock);
        return -1;
    }

    an->universe = universe;
    an->sequence = 1;
    return 0;
}

/**
 * @brief Build one ArtDmx packet holding all 512 levels and send it to the node.
 * @param an Pointer to the Art-Net context.
 * @param levels The DMX channel levels to send.
 * @return 0 on success, -1 on failure.
 */
int artnet_send(artnet_t *an, const uint8_t levels[DMX_CHANNELS])
{
    uint8_t pkt[ARTDMX_HEADER + DMX_CHANNELS];

    memcpy(pkt, "Art-Net", 8);           // 0-7   ID: "Art-Net" plus '\0'
    pkt[8]  = 0x00;                      // 8-9   OpCode 0x5000 = ArtDmx,
    pkt[9]  = 0x50;                      //       sent LOW byte first
    pkt[10] = 0;                         // 10-11 protocol version 14,
    pkt[11] = 14;                        //       sent HIGH byte first
    pkt[12] = an->sequence;              // 12    sequence (helps node reorder)
    pkt[13] = 0;                         // 13    physical input port (unused)
    pkt[14] = an->universe & 0xFF;       // 14    SubUni: low 8 bits of universe
    pkt[15] = (an->universe >> 8) & 0x7F;// 15    Net: high 7 bits of universe
    pkt[16] = (DMX_CHANNELS >> 8) & 0xFF;// 16-17 data length (512),
    pkt[17] = DMX_CHANNELS & 0xFF;       //       HIGH byte first
    memcpy(pkt + ARTDMX_HEADER, levels, DMX_CHANNELS);   // 18+ channel levels

    // Next sequence number: 1..255, then wrap to 1 (0 means "off")
    an->sequence = (an->sequence == 255) ? 1 : an->sequence + 1;

    ssize_t n = sendto(an->sock, pkt, sizeof(pkt), 0, (struct sockaddr *)&an->dest, sizeof(an->dest));
    
    if (n != (ssize_t)sizeof(pkt)) {
        perror("artnet: sendto");
        return -1;
    }
    return 0;
}

/**
 * @brief Close the UDP socket.
 * @param an Pointer to the Art-Net context.
 */
void artnet_close(artnet_t *an)
{
    if (an->sock >= 0)
        close(an->sock);
    an->sock = -1;
}