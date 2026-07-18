#include "kernel/types.h"
#include "user/user.h"

/*
Write a program that uses UNIX system calls to ''ping-pong'' a byte 
between two processes over a pair of pipes, one for each direction. 
The parent should send a byte to the child; the child should print "<pid>: 
received ping", where <pid> is its process ID, 
write the byte on the pipe to the parent, and exit; 
the parent should read the byte from the child, 
print "<pid>: received pong", and exit. 
Your solution should be in the file user/pingpong.c.
*/

int main (int argc, char *argv[])
{
    if (argc != 1) {
        fprintf(2, "Usage: pingpong\n");
        exit(1);
    }

    int p_p2c[2], p_c2p[2];
    if (pipe(p_p2c) < 0 || pipe(p_c2p) < 0) {
        fprintf(2, "pipe failed\n");
        exit(1);
    }

    int pid = fork();
    if(pid < 0) {
        fprintf(2, "fork failed\n");
        exit(1);
    }

    char buf[1];
    if(pid == 0) { // child
        close(p_p2c[1]);
        close(p_c2p[0]);

        read(p_p2c[0], buf, sizeof(buf));
        close(p_p2c[0]);
        fprintf(1, "%d: received ping\n", getpid());
        write(p_c2p[1], "\0", 1);
        close(p_c2p[1]);
    } else { // parrent
        close(p_p2c[0]);
        close(p_c2p[1]);

        write(p_p2c[1], "\0", 1);
        close(p_p2c[1]);
        read(p_c2p[0], buf, sizeof(buf));
        close(p_c2p[0]);
        fprintf(1, "%d: received pong\n", getpid());
        wait((int *) 0);
    }

    exit(0);
}