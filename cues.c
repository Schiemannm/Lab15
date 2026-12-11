/**
 * @file cues.c
 * @brief Lab 15 - read a show file into a cue list.
 * @details Show file format one per line: # Comment
 *         <cue#> <fade seconds> <name> <settings...>
 * @author Matthew Schiemann
 * @copyright 2026, Matthew Schiemann
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cues.h"

#define LINE_LEN 1024

static int parse_setting(const char *tok, cue_t *cue);
static int add_cue(cuelist_t *list, const cue_t *cue);

/**
 * @brief Read every cue in `filename` into `list`.
 * @param filename The name of the show file to read.
 * @param list The cue list to populate.
 * @return The number of cues loaded, or -1 on error (list is left empty).
 */
int cues_load(const char *filename, cuelist_t *list)
{
    list->cues = NULL;
    list->count = 0;
    list->capacity = 0;

    // Opens the file for reading and reurns -1 on err
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        perror(filename);
        return -1;
    }

    char line[LINE_LEN];
    int lineno = 0;
    int ok = 1;                       // becomes 0 on the first error

    while (ok && fgets(line, sizeof(line), fp) != NULL) {
        lineno++;

        // Skip leading spaces; ignore blank lines and comments
        char *p = line;
        while (isspace((unsigned char)*p)) p++;
        if (*p == '\0' || *p == '#')
            continue;

        cue_t cue;
        memset(&cue, 0, sizeof(cue));     // every channel starts at 0

        // First three fields: cue number, fade time, name.
        // %n stores how many characters were read so far.
        int used = 0;
        if (sscanf(p, "%d %lf %31s %n", &cue.number, &cue.fade, cue.name, &used) < 3
            || cue.fade < 0) {
            fprintf(stderr, "%s:%d: expected <cue#> <fade> <name>\n", filename, lineno);
            ok = 0;
            break;
        }

        // The rest of the line is settings separated by spaces
        char *save = NULL;
        for (char *tok = strtok_r(p + used, " \t\r\n", &save);
             tok != NULL;
             tok = strtok_r(NULL, " \t\r\n", &save)) {
            if (parse_setting(tok, &cue) < 0) {
                fprintf(stderr, "%s:%d: bad setting '%s'\n", filename, lineno, tok);
                ok = 0;
                break;
            }
        }

        if (ok && add_cue(list, &cue) < 0)
            ok = 0;
    }
    fclose(fp);

    if (ok && list->count == 0) {
        fprintf(stderr, "%s: no cues found\n", filename);
        ok = 0;
    }
    if (!ok) {
        cues_free(list);              // don't leak a half-built list
        return -1;
    }
    return list->count;
}

/**
 * @brief Apply one setting like "5=200" or "p1-10=255,0,0" to a cue.
 * @param tok The setting string to parse.
 * @param cue The cue to apply the setting to.
 * @return 0 if it was valid, -1 if not.
 * @details Googled about input parsing again in C to see if
 * there's a better way than sscanf, and found this page:
 * https://stackoverflow.com/questions/9210528/how-to-parse-a-string-in-c
 */

static int parse_setting(const char *tok, cue_t *cue)
{
    int a, b, r, g, bl, level, n = 0;

    if (tok[0] == 'p' || tok[0] == 'P') {
        // Pixel range "pA-B=R,G,B", or single pixel "pA=R,G,B"
        if (sscanf(tok + 1, "%d-%d=%d,%d,%d%n", &a, &b, &r, &g, &bl, &n) == 5
            && tok[1 + n] == '\0') {
            // range form: a and b are both set
        }
        else if (sscanf(tok + 1, "%d=%d,%d,%d%n", &a, &r, &g, &bl, &n) == 4
                 && tok[1 + n] == '\0') {
            b = a;                           // single pixel: range of one
        }
        else {
            return -1;
        }

        // Each pixel uses 3 channels, so the last pixel must fit in 512
        if (a < 1 || b < a || b * 3 > DMX_CHANNELS)
            return -1;
        if (r < 0 || r > 255 || g < 0 || g > 255 || bl < 0 || bl > 255)
            return -1;

        for (int px = a; px <= b; px++) {
            int ch = (px - 1) * 3;           // array index of this pixel's red
            cue->levels[ch]     = r;
            cue->levels[ch + 1] = g;
            cue->levels[ch + 2] = bl;
        }
        return 0;
    }

    // Single channel "ch=level"
    if (sscanf(tok, "%d=%d%n", &a, &level, &n) != 2 || tok[n] != '\0')
        return -1;
    if (a < 1 || a > DMX_CHANNELS || level < 0 || level > 255)
        return -1;
    cue->levels[a - 1] = level;              // channel 1 is index 0
    return 0;
}

/**
 * @brief Append a cue, growing the array with realloc when it is full.
 * @param list The cue list to append to.
 * @param cue The cue to append.
 * @return 0 on success, -1 if out of memory.
 */
static int add_cue(cuelist_t *list, const cue_t *cue)
{
    if (list->count == list->capacity) {
        int newcap = (list->capacity == 0) ? 4 : list->capacity * 2;
        cue_t *bigger = realloc(list->cues, newcap * sizeof(cue_t));
        if (bigger == NULL) {
            perror("realloc");
            return -1;
        }
        list->cues = bigger;
        list->capacity = newcap;
    }
    list->cues[list->count++] = *cue;        // copy the whole struct in
    return 0;
}

/**
 * @brief Free the cue array and reset the list.
 * @param list The cue list to free.
 */
void cues_free(cuelist_t *list)
{
    free(list->cues);
    list->cues = NULL;
    list->count = 0;
    list->capacity = 0;
}