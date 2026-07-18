#include "kernel/types.h"
#include "user/user.h"

/*
Write a concurrent version of prime sieve using pipes. 
This idea is due to Doug McIlroy, inventor of Unix pipes. 
The picture halfway down this page and the surrounding text explain how to do it. 
Your solution should be in the file user/primes.c.

Your goal is to use pipe and fork to set up the pipeline. 
The first process feeds the numbers 2 through 35 into the pipeline. 
For each prime number, you will arrange to create one process 
that reads from its left neighbor over a pipe and 
writes to its right neighbor over another pipe. 
Since xv6 has limited number of file descriptors and processes, 
the first process can stop at 35.
*/

/* 
p = get a number from left neighbor
print p
loop:
    n = get a number from left neighbor
    if (p does not divide n)
        send n to right neighbor
*/ 
void filter(int read_fd) {
    int prime, num;
    if(read(read_fd, &prime, sizeof(int)) <= 0)
        return;
    // print the first number get from left, should be a prime number
    fprintf(1, "prime %d\n", prime);

    int write_fd = -1;
    int pid;
    int p[2];
    while(read(read_fd, &num, sizeof(int)) > 0) {
        if(num % prime == 0)
            continue;
        
        // num % p != 0, should pass the num to right
        if(write_fd == -1) { // if right isn't exist, create it
            pipe(p);
            pid = fork();
            if(pid < 0) {
                fprintf(2, "fork failed\n");
                exit(1);
            }
            if (pid == 0) { // child
                close(p[1]);
                close(0);
                dup(p[0]);
                close(p[0]);
                filter(0);
                exit(0);
            } else { // parrent
                close(p[0]);
                write_fd = p[1];
            }
        }

        write(write_fd, &num, sizeof(int));
    }

    if (write_fd != -1) {       
        close(write_fd);        
        wait((int *) 0);        
    }
    return;
}

int main (int argc, char *argv[])
{
    if (argc != 1) {
        fprintf(2, "Usage: primes\n");
        exit(1);
    }
    int p[2], MAX = 35;
    pipe(p);

    int pid;
    pid = fork();
    if (pid < 0) {
        fprintf(2, "fork failed\n");
        exit(1);
    }
    if (pid == 0) { // child
        close(p[1]);
        close(0);
        dup(p[0]);
        close(p[0]);
        filter(0);
    } else { // parrent
        // pass all number in the first time
        close(p[0]);
        for(int i = 2; i <= MAX; i++)
            write(p[1], &i, sizeof(int));
        close(p[1]);
        wait((int *) 0);
    }
    exit(0);
}