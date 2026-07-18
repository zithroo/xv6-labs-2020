#include "kernel/types.h"
#include "user/user.h"

/*
Implement the UNIX program sleep for xv6; 
your sleep should pause for a user-specified number of ticks. 
A tick is a notion of time defined by the xv6 kernel, 
namely the time between two interrupts from the timer chip. 
Your solution should be in the file user/sleep.c.
*/

int main (int argc, char *argv[])
{
    int ticks;
    if(argc < 2) { // $ sleep 10, at least 2 argument
        // stderr
        fprintf(2, "Usage: sleep <ticks>\n");
        exit(1);
    }
    // handle ticks: str -> int
    ticks = atoi(argv[1]);
    sleep(ticks);
    exit(0);
}


