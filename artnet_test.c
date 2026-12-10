/* artnet_test.c
 * temporary test: turn all 20 pixels one color.
 * Build: gcc -Wall -o artnet_test artnet_test.c artnet.c
 * Run:   ./artnet_test 192.168.1.40 255 0 0     (IP R G B) 
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "artnet.h"

int main(int argc, char *argv[])
{
    if (argc != 5) {
        printf("Use: %s <node IP> <R> <G> <B>\n", argv[0]);
        return 1;
    }
    artnet_t an;
    if (artnet_open(&an, argv[1], 0) < 0)
        return 1;

    uint8_t levels[DMX_CHANNELS];
    memset(levels, 0, sizeof(levels));      // Initialize all channels to 0 (off)
    for (int p = 0; p < 20; p++) {           // 20 pixels, 3 channels each
        levels[p * 3 + 0] = atoi(argv[2]);   // R
        levels[p * 3 + 1] = atoi(argv[3]);   // G
        levels[p * 3 + 2] = atoi(argv[4]);   // B
    }

    // Send for 3 seconds at about 40 frames per second
    for (int i = 0; i < 120; i++) {
        if (artnet_send(&an, levels) < 0) break;
        usleep(25000);
    }
    printf("sent 120 frames to %s\n", argv[1]);
    artnet_close(&an);
    return 0;
}