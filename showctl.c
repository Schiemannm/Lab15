/**
 * @file showctl.c
 * @brief Lab 15 - DMX lighting cue controller.
 * @details Loads a show file of cues and plays them back on an Art-Net
 *          node. The operator types commands (GO, BACK, BLACKOUT, QUIT);
 *          output thread crossfades between cues and sends the DMX
 *          universe about 40 times per second.
 * @author Matthew Schiemann
 * @copyright 2026, Matthew Schiemann
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include "artnet.h"
#include "cues.h"

#define DEFAULT_FPS 40

// ========= STRUCTS ============
// State shared by the main thread and the output thread.
// Every field is protected by mutex `lock`.
typedef struct {
    pthread_mutex_t lock;
    uint8_t from[DMX_CHANNELS];   // levels when the current fade started
    uint8_t to[DMX_CHANNELS];     // levels the fade is heading to
    uint8_t out[DMX_CHANNELS];    // levels being sent right now
    struct timespec start;        // when the current fade started
    double fade;                  // length of the current fade (seconds)
    int running;                  // output thread stops when this is 0
} show_state_t;

// Everything the output thread needs (passed as its one argument)
typedef struct {
    show_state_t    *state;     // shared state with the main thread
    artnet_t        *artnet;    // Art-Net output object
    int             fps;        // frames per second to send for the artnet
} output_args_t;


    // run in a separate thread to send Art-Net frames
static void     *output_thread(void *arg);         
    // called by the main thread to start a fade
static void     start_fade(show_state_t *st, const uint8_t target[DMX_CHANNELS], double fade);  
    // how many seconds (with fraction) since `start`
static double   seconds_since(const struct timespec *start);   
    // print usage information                                 
static void     show_help(void);                                                                

int main(int argc, char *argv[])
{
    int c;
    const char *showfile = NULL;
    const char *ip = NULL;
    int universe = 0;
    int fps = DEFAULT_FPS;

    // Command-line options
    // Looked up getopt() usage in C: 
    // https://www.gnu.org/software/libc/manual/html_node/Example-of-Getopt.html
    // Interesting how you can use a colon after the option letter to 
    // indicate it takes an argument.
    while ((c = getopt(argc, argv, "f:i:u:r:h")) != -1) {     // -1 means no more options
        switch (c) {
            case 'f': 
                showfile = optarg; 
                break;
            case 'i': 
                ip = optarg; 
                break;
            case 'u': 
                universe = atoi(optarg); 
                break;
            case 'r': 
                fps = atoi(optarg); 
                break;
            case 'h': 
                show_help(); 
                return 0;
            default:  
                show_help(); 
                return 1;
        }
    }

    // Make sure that they provided both a show file and an IP address, 
    // otherwise we can't run.
    if (showfile == NULL || ip == NULL) {
        fprintf(stderr, "showctl: -f <show file> and -i <node IP> are required\n");
        show_help();
        return 1;
    }
    // Make sure (if provided) that the universe and fps are in valid ranges.
    if (universe < 0 || universe > 32767 || fps < 1 || fps > 44) {
        fprintf(stderr, "showctl: universe must be 0-32767 and fps 1-44\n");
        return 1;
    }

    // Load the show
    // Uses dynamic memory to hold the cues, so we can have as many as we want.
    cuelist_t show;
    if (cues_load(showfile, &show) < 0)
        return 1;
    printf("Loaded %d cues from %s\n", show.count, showfile);

    // Open the Art-Net output
    artnet_t artnet;
    if (artnet_open(&artnet, ip, universe) < 0) {
        cues_free(&show);
        return 1;
    }

    // Shared state starts dark, then start the output thread 
    show_state_t state;
    memset(&state, 0, sizeof(state));               // start with all channels at 0
    pthread_mutex_init(&state.lock, NULL);          // Create the mutex for the shared state so  it can be safely accessed by multiple threads.
    clock_gettime(CLOCK_MONOTONIC, &state.start);   // 
    state.running = 1;

    output_args_t oargs = { &state, &artnet, fps }; // Arguments for the output thread with what it needs to know: the shared state, the Art-Net object, and the frames per second.

    // Creates a new thread that will run the output_thread function, 
    // passing it the oargs struct as an argument.
    pthread_t tid;
    if (pthread_create(&tid, NULL, output_thread, &oargs) != 0) {   // if pthread_create returns non-zero, it means there was an error creating the thread.
        perror("pthread_create");                                   // Print an error message to stderr if thread creation fails.
        artnet_close(&artnet);                                      // Close the Art-Net connection to clean up resources.
        cues_free(&show);                                           // Free the memory allocated for the cue list to avoid memory leaks.
        return 1;                                                   // kill the program with a non-zero exit code to indicate failure.
    }
    

    printf("Sending universe %d to %s at %d fps\n", universe, ip, fps);
    printf("Commands: [Enter]=GO  b=BACK  x=BLACKOUT  q=QUIT\n");

    // Fall into Operator command loop
    // -------------------------------
    int     current = -1;                       // index of the last cue run
    uint8_t dark[DMX_CHANNELS] = {0};           // Just a convenient array of 512 zeros to represent a blackout state
    char    line[64];                           // Buffer to hold user input from the command line.


    while (1) {
        if (current >= 0)
            printf("[cue %d %s] > ", show.cues[current].number, show.cues[current].name);
        else
            printf("[no cue] > ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL)   // Ctrl+D
            break;
        line[strcspn(line, "\n")] = '\0';


        if (line[0] == '\0') {                          // Enter = GO
            if (current + 1 >= show.count) {
                printf("End of show (no more cues)\n");
                continue;
            }
            current++;
            cue_t *cue = &show.cues[current];
            printf("GO cue %d \"%s\" (fade %.1fs)\n", cue->number, cue->name, cue->fade);
            start_fade(&state, cue->levels, cue->fade);
        } else if (!strcmp(line, "b")) {                  // BACK

            if (current <= 0) {
                printf("Already at the first cue\n");
                continue;
            }

            current--;
            cue_t *cue = &show.cues[current];
            printf("BACK to cue %d \"%s\" (fade %.1fs)\n", cue->number, cue->name, cue->fade);
            start_fade(&state, cue->levels, cue->fade);
        } else if (!strcmp(line, "x")) {                  // BLACKOUT, instantly
            printf("BLACKOUT\n");
            start_fade(&state, dark, 0.0);
        } else if (!strcmp(line, "q")) {                  // QUIT
            break;
        } else {
            printf("Unknown command '%s'\n", line);
        }
    }

    // Shut down: stop the thread, send one last dark frame, clean up 
    pthread_mutex_lock(&state.lock);
    state.running = 0;
    pthread_mutex_unlock(&state.lock);
    pthread_join(tid, NULL);

    artnet_send(&artnet, dark);
    artnet_close(&artnet);
    pthread_mutex_destroy(&state.lock);
    cues_free(&show);
    printf("showctl: lights out, goodbye\n");
    return 0;
}



/**
 * @brief Begin a fade from whatever is on stage now to `target` over `fade` seconds.
 * @param st The show state.
 * @param target The target levels.
 * @param fade The fade time in seconds.
 */
static void start_fade(show_state_t *st, const uint8_t target[DMX_CHANNELS], double fade)
{
    pthread_mutex_lock(&st->lock);
    memcpy(st->from, st->out, DMX_CHANNELS);    // start from the current look
    memcpy(st->to, target, DMX_CHANNELS);
    st->fade = fade;
    clock_gettime(CLOCK_MONOTONIC, &st->start);
    pthread_mutex_unlock(&st->lock);
}


/**
 * @brief Output thread: about `fps` times per second, work out how far along the
 *        fade is, compute every channel's level, and send one Art-Net frame.
 * @param arg The arguments for the output thread.
 * @return NULL.
 */
static void *output_thread(void *arg)
{
    output_args_t *a = (output_args_t *)arg;
    show_state_t *st = a->state;
    long period_ns = 1000000000L / a->fps;      // time between frames
    uint8_t frame[DMX_CHANNELS];

    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);

    while (1) {
        pthread_mutex_lock(&st->lock);
        if (!st->running) {
            pthread_mutex_unlock(&st->lock);
            break;
        }

        // Fraction of the fade done: 0.0 at the start, 1.0 when finished
        double t = 1.0;
        if (st->fade > 0.0) {
            t = seconds_since(&st->start) / st->fade;
            if (t > 1.0) t = 1.0;
        }

        // Linear crossfade of every channel from `from` to `to`
        for (int i = 0; i < DMX_CHANNELS; i++) {
            double level = st->from[i] + (st->to[i] - st->from[i]) * t;
            st->out[i] = (uint8_t)(level + 0.5);    // round to nearest
        }
        memcpy(frame, st->out, DMX_CHANNELS);       // copy, then unlock
        pthread_mutex_unlock(&st->lock);

        artnet_send(a->artnet, frame);              // network I/O outside the lock

        // Sleep until the next frame time (absolute, so timing doesn't drift) Looked up from google on how to make it absolute
        // sleep in C: https://man7.org/linux/man-pages/man2/clock_nanosleep.2.html
        next.tv_nsec += period_ns;
        while (next.tv_nsec >= 1000000000L) {
            next.tv_nsec -= 1000000000L;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
    }
    return NULL;
}


/**
 * @brief Seconds (with fraction) since `start`, using the monotonic clock.
 * @param start The starting time.
 * @return The number of seconds since `start`.
 */
static double seconds_since(const struct timespec *start)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec - start->tv_sec) + (now.tv_nsec - start->tv_nsec) / 1e9;
}

static void show_help(void)
{
    printf("Use: showctl -f <show file> -i <node IP> [options]\n");
    printf("  -f <file>   Show file of cues (required)\n");
    printf("  -i <ip>     Art-Net node IP address, or a broadcast address (required)\n");
    printf("  -u <num>    Art-Net universe, 0-32767 (default 0)\n");
    printf("  -r <fps>    Frames per second sent, 1-44 (default %d)\n", DEFAULT_FPS);
    printf("  -h          Show this help\n");
    printf("Commands while running: [Enter]=GO  b=BACK  x=BLACKOUT  q=QUIT\n");
    printf("Example: ./showctl -f show.txt -i 192.168.1.40\n");
}