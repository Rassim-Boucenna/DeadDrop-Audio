#define _POSIX_C_SOURCE 200809L
#include <ncurses.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t start_server_bg(void) {
    pid_t pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        /* Detach from terminal control and silence server stdout/stderr */
        setsid();
        freopen("/tmp/deaddrop_server.log", "w", stdout);
        freopen("/tmp/deaddrop_server.err", "w", stderr);
        execlp("python3", "python3", "server.py", (char *)NULL);
        _exit(127);
    }
    return pid;
}

static void stop_server_bg(pid_t pid) {
    if (pid > 0) {
        kill(pid, SIGTERM);
        waitpid(pid, NULL, 0);
    }
}

static void run_cmd_to_log(WINDOW *log_win, const char *cmd) {
    werase(log_win);
    box(log_win, 0, 0);
    mvwprintw(log_win, 1, 2, "Execution : %.220s", cmd);
    wrefresh(log_win);

    FILE *fp = popen(cmd, "r");
    if (!fp) {
        mvwprintw(log_win, 3, 2, "Erreur : impossible de lancer la commande.");
        wrefresh(log_win);
        return;
    }

    char line[256];
    int row = 3;
    int max_y, max_x;
    getmaxyx(log_win, max_y, max_x);
    (void)max_x;

    while (fgets(line, sizeof(line), fp) != NULL && row < max_y - 1) {
        line[strcspn(line, "\n")] = '\0';
        mvwprintw(log_win, row++, 2, "%.240s", line);
        wrefresh(log_win);
    }
    pclose(fp);
}

static void build_encode_cmd(char *dst, size_t dst_sz, const char *msg, const char *key) {
    if (key[0] != '\0') {
        snprintf(dst, dst_sz,
                 "./deaddrop encode \"%s\" ui_out.wav --key \"%s\" && aplay ui_out.wav 2>&1",
                 msg, key);
    } else {
        snprintf(dst, dst_sz,
                 "./deaddrop encode \"%s\" ui_out.wav && aplay ui_out.wav 2>&1",
                 msg);
    }
}

static void build_decode_cmd(char *dst, size_t dst_sz, const char *key) {
    if (key[0] != '\0') {
        snprintf(dst, dst_sz,
                 "arecord -f S16_LE -r 44100 -c 1 -t raw | ./deaddrop decode - --key \"%s\"",
                 key);
    } else {
        snprintf(dst, dst_sz,
                 "arecord -f S16_LE -r 44100 -c 1 -t raw | ./deaddrop decode -");
    }
}

int main(void) {
    char message[128] = "ici le tel";
    char key[64] = "";
    char cmd[512];

    pid_t server_pid = start_server_bg();

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);

    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    WINDOW *log_win = newwin(rows - 12, cols - 4, 11, 2);

    while (1) {
        clear();
        box(stdscr, 0, 0);
        mvprintw(1, 3, "DeadDrop-Audio - Interface C (ncurses)");
        mvprintw(2, 3, "Serveur web : %s (PID %d | logs /tmp/deaddrop_server.log)",
                 server_pid > 0 ? "ACTIF" : "ERREUR", server_pid);
        mvprintw(4, 3, "[1] Message : %s", message);
        mvprintw(5, 3, "[2] Cle     : %s", key[0] ? key : "(aucune - sans mot de passe)");
        mvprintw(7, 3, "[E] Encoder + Jouer   |   [L] Ecouter / Decoder   |   [Q] Quitter");
        mvprintw(8, 3, "Appuie sur 1 ou 2 pour modifier (laisser vide pour sans cle), puis E, L ou Q.");
        refresh();

        box(log_win, 0, 0);
        wrefresh(log_win);

        int ch = getch();
        if (ch == 'q' || ch == 'Q') {
            break;
        } else if (ch == '1') {
            echo();
            mvprintw(4, 17, "                                                  ");
            move(4, 17);
            getnstr(message, sizeof(message) - 1);
            noecho();
        } else if (ch == '2') {
            echo();
            mvprintw(5, 17, "                                                  ");
            move(5, 17);
            getnstr(key, sizeof(key) - 1);
            noecho();
        } else if (ch == 'e' || ch == 'E') {
            build_encode_cmd(cmd, sizeof(cmd), message, key);
            run_cmd_to_log(log_win, cmd);
            wgetch(log_win);
        } else if (ch == 'l' || ch == 'L') {
            def_prog_mode();
            endwin();
            printf("\n[*] Ecoute active (Ctrl+C pour revenir a l'UI)...\n");
            build_decode_cmd(cmd, sizeof(cmd), key);
            system(cmd);
            reset_prog_mode();
            refresh();
        }
    }

    delwin(log_win);
    endwin();
    stop_server_bg(server_pid);
    return 0;
}