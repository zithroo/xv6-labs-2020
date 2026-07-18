#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

/*
Write a simple version of the UNIX xargs program: read lines from the standard input and 
run a command for each line, supplying the line as arguments to the command. 
Your solution should be in the file user/xargs.c.

Linux: 
從stdin讀取資料，以空白字元或換行作為分隔，將輸入的資料切割成多個字串
xargs <指令>
xargs -n 1 (一次讀取上限為1個)
xargs -d \n (指定'\n'為分隔，空白就不算)
有些指令無法用pipe，就要用 xargs 當橋梁
參數太長會 自動分批 傳下去
e.g.: find . -name "*.c" | xargs rm -f  or find . -name '*.c' | xargs grep 'stdlib.h'
*/

void exec_each_line(char *argv[]) {
    int pid = fork();
    if(pid < 0) {
        fprintf(2, "fork failed\n");
        exit(1);
    } else if (pid == 0) { // child
        if(exec(argv[0], argv) < 0) {
            fprintf(2, "exec failed\n");
            exit(1);
        }
        
    } else { // parrent
        wait((int *) 0);
    }
}

int main (int argc, char *argv[]) {
    char *args[MAXARG];
    char default_cmd[] = "echo";

    if(argc < 2) {
        args[0] = default_cmd;
        argc++;
    } else {
        for(int i = 1; i < argc; i++)
            args[i-1] = argv[i];
    }
    
    char buf[1024];
    for(int p = 0; p < 1024 && read(0, &buf[p], 1) > 0; p++) {
        if(buf[p] == ' ')
            buf[p] = '\0';
        
        if(buf[p] == '\n') {
            // prepare args then exec()
            int new_argc = argc -1;
            buf[p] = '\0';

            int start = 0;
            for(int end = 0; end <= p; end++) {
                if(buf[end] == '\0') {
                    // prevent "a", " ", " ", "b" <- multiple space
                    if(start != end) {
                        if(new_argc >= MAXARG - 1) {
                            fprintf(2, "xargs: too many arguments\n");
                            exit(1);
                        }
                        args[new_argc++] = &buf[start];
                    }
                    start = end + 1;
                }
            }
            // exec的args最後必須是NULL
            args[new_argc] = 0;
            
            // reset the buffer
            p = -1;
            exec_each_line(args);
        }
    }
    exit(0);
}