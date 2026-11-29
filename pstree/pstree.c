#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <ctype.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>

static struct option long_options[] = {
    {"show-pids",    no_argument, 0, 'p'},
    {"numeric-sort", no_argument, 0, 'n'},
    {"version",      no_argument, 0, 'V'},
    {0, 0, 0, 0}
};

int show_pids = 0;
int numeric_sort = 0;

static int read_comm(pid_t pid, char *buf, size_t n) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(buf, (int)n, f)) { fclose(f); return -1; }
    buf[strcspn(buf, "\n")] = 0;
    fclose(f);
    return 0;
}

static int get_ppid_from_stat(pid_t pid, pid_t *ppid_out) {
    char path[64], line[4096];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(line, sizeof(line), f)) { fclose(f); return -1; }
    fclose(f);

    int id, ppid;
    char comm[256], state;
    if (sscanf(line, "%d (%255[^)]) %c %d", &id, comm, &state, &ppid) != 4) return -1;
    *ppid_out = (pid_t)ppid;
    return 0;
}

static void print_node(const char *comm, pid_t pid) {
    printf("%s", comm);
    if (show_pids) {
        printf("(%d)", (int)pid);
    }
}

void print_tree(pid_t pid, int level){
    DIR *d = opendir("/proc");
    if (!d) { perror("opendir /proc"); return; }

    struct dirent *de;
    while ((de = readdir(d)) != NULL){
        if(!isdigit((unsigned char)de->d_name[0])) continue;
        pid_t child_pid = (pid_t)atoi(de->d_name);
        pid_t ppid;
        if(get_ppid_from_stat(child_pid, &ppid) != 0) continue;
        if(ppid != pid) continue;
        char comm[256] = "?";
        read_comm(child_pid, comm, sizeof comm);
        for(int i = 0;i < level;i++) printf("   ");
        printf("  |- ");
        print_node(comm, child_pid);
        printf("\n");
        print_tree(child_pid, level + 1);
    }
    closedir(d);
}

int main(int argc, char *argv[]) {
    int opt;
    while((opt = getopt_long(argc, argv, "pnV", long_options, NULL)) != -1){
        switch(opt){
            case 'p':
            show_pids = 1;
            break;
            case 'n':
            numeric_sort = 1;
            break;
            case 'V':
            printf("pstree version 1.0\n");
            return 0;
            default:
            fprintf(stderr, "Usage: %s [-p] [-n] [-V]\n, argv[0]");
            return 1;
        }

    }
    pid_t self = getpid();
    pid_t parent = getppid();

    char self_comm[256] = "?", parent_comm[256] = "?";
    read_comm(self, self_comm, sizeof self_comm);
    read_comm(parent, parent_comm, sizeof parent_comm);

    print_node(parent_comm, parent);
    printf("\n");

    DIR *d = opendir("/proc");
    if (!d) { perror("opendir /proc"); return 1; }

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!isdigit((unsigned char)de->d_name[0])) continue;
        pid_t pid = (pid_t)atoi(de->d_name);

        pid_t ppid;
        if (get_ppid_from_stat(pid, &ppid) != 0) continue;
        if (ppid != parent) continue;

        char comm[256] = "?";
        read_comm(pid, comm, sizeof comm);

        printf("  |- ");
        print_node(comm, pid);
        printf("%s\n", (pid == self) ? "  <== me" : "");
        print_tree(pid, 1);
    }

    closedir(d);
    return 0;
}
