/* What lx.exe (session/lx.c) and lx-run (session/lx-run.c) say to each other
 * over their socket: frames of a type, a length (32 bits, little endian) and
 * that many bytes. */
#ifndef LX_H
#define LX_H

#define LX_HEADER 5
#define LX_FRAME 32768 /* the most bytes in a frame */

/* From lx.exe */
#define LX_INPUT 'I'     /* bytes for the program's input */
#define LX_INPUT_END 'E' /* its input has ended */
#define LX_SIZE 'W'      /* the console's size: "COLUMNSxROWS" */
#define LX_INTERRUPT 'C' /* Ctrl+C, where it is no key for the pseudo-terminal */
#define LX_BREAK 'B'     /* Ctrl+Break: end the program */
#define LX_QUIET 'Q'     /* the answer to LX_ENDED: no more input comes */

/* From lx-run */
#define LX_TERMINAL 'T' /* what the pseudo-terminal shows, for the console */
#define LX_OUTPUT 'O'   /* what went into the pipes for output and errors */
#define LX_ERROR 'R'
#define LX_TAKEN 'A'  /* how many bytes of input the program was given (32 bits) */
#define LX_ENDED 'D'  /* the program has ended */
#define LX_UNREAD 'U' /* keys that it was given and did not read */
#define LX_STATUS 'X' /* its exit code (32 bits); the last frame */

/* How much input may be on its way without LX_TAKEN. */
#define LX_WINDOW 262144

#endif
