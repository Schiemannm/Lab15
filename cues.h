/**********************************************
* Filename:    cues.h
* Description: Lab 15 - cue list for the DMX show controller.
*              A show file is read into a dynamically sized array of cues.
*              Each cue is a complete "look": a level for all 512 channels
*              plus a fade time and a name.
* Author:      Matthew Schiemann
***********************************************/
#ifndef CUES_H
#define CUES_H

#include <stdint.h>
#include "artnet.h"          // DMX_CHANNELS

#define CUE_NAME_LEN 32

// One cue: what every channel should be, and how long to fade there
typedef struct {
    int     number;                  // cue number from the show file
    double  fade;                    // fade time in seconds
    char    name[CUE_NAME_LEN];      // short name, e.g. "Sunset"
    uint8_t levels[DMX_CHANNELS];    // target level for each channel
} cue_t;

// A growable array of cues (dynamic memory)
typedef struct {
    cue_t *cues;       // malloc'd array
    int    count;      // cues in use
    int    capacity;   // cues allocated
} cuelist_t;

int  cues_load(const char *filename, cuelist_t *list);
void cues_free(cuelist_t *list);

#endif