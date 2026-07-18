#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

void find (char *path, char *file) {
    char buf[512], *p;
    int fd;
    struct dirent de; // datablock: each directory containing a sequence of dirent
    struct stat st; // matadata: information of directory
    
    if ((fd = open(path, 0)) < 0) {
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }
    if (fstat(fd, &st) < 0) {
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    switch (st.type)
    {
    case T_DIR:
        // current path + '/' + "filename" + '\0' too long
        if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
            printf("ls: path too long\n");
            break;
        }
        // concatenate path: e.g. "./abc" -> "./abc/" note that the last word != '\0'
        strcpy(buf, path);
        p = buf+strlen(buf);
        *p++ = '/';

        // directory 裝很多struct dirent，每次讀一個 (下面的檔案) 出來
        while(read(fd, &de, sizeof(de)) == sizeof(de)) {
            // file has been removed, then this inum was set to 0 (Unlink)
            // only when nlink = 0, then truly remove
            if(de.inum == 0)
                continue;
            // ignore self and parrent
            if(!strcmp(de.name, ".") || !strcmp(de.name, ".."))
                continue;

            // update path
            memmove(p, de.name, DIRSIZ); // memove (dest, src, length)
            p[DIRSIZ] = 0;
            if(stat(buf, &st) < 0)
                continue;
            
            if(strcmp(de.name, file) == 0)
                fprintf(1, "%s\n", buf);

            if(st.type == T_DIR)
                find(buf, file);
        }
        break;
    
    default:
        fprintf(2, "find: <%s> is not a directory\n", path);
        break;
    }

    close(fd);
    return;
}

/*
Write a simple version of the UNIX find program: 
find all the files in a directory tree with a specific name. 
Your solution should be in the file user/find.c.

find [路徑] [檔名]
*/

int main (int argc, char *argv[])
{
    if(argc < 3){
        fprintf(2, "Usage: find <path> <filename>\n");
        exit(1);
    }
    else {
        find(argv[1], argv[2]);
    }
    exit(0);
}