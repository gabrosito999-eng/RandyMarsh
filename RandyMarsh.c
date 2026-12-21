#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHAR_W 9
#define CHAR_H 16
#define COLS 80
#define ROWS 25
#define WIN_W (COLS * CHAR_W) // 720px
#define WIN_H (ROWS * CHAR_H) // 400px

#define MAX_FILES 256
#define MAX_LINES 2000
#define MAX_COLS  256

typedef struct {
    char name[256];
    int is_dir;
} Entry;

Entry entries[MAX_FILES];
int total_entries = 0;
int sel = 0;

int input_mode = 0;     // 0 = normal, 1 = nuevo archivo, 2 = nueva carpeta
int confirm_delete = 0; // 0 = no, 1 = esperando S/N
char input_buf[128] = "";

char buf[MAX_LINES][MAX_COLS];
int num_lines = 1;
int cx = 0, cy = 0, row_offset = 0;
char current_file[128] = "";
char status_msg[256] = "";
int mode = 0; // 0 = Menu GRUB, 1 = Editor

int cmp_entries(const void *a, const void *b) {
    const Entry *ea = (const Entry *)a;
    const Entry *eb = (const Entry *)b;
    if (strcmp(ea->name, "..") == 0) return -1;
    if (strcmp(eb->name, "..") == 0) return 1;
    if (ea->is_dir != eb->is_dir) return eb->is_dir - ea->is_dir; // carpetas primero
    return strcasecmp(ea->name, eb->name);
}

void liberar_entries() {
    total_entries = 0;
    sel = 0;
}

void cargar_archivos() {
    liberar_entries();
    DIR *d = opendir(".");
    if (!d) return;

    struct dirent *dir;
    while ((dir = readdir(d)) != NULL && total_entries < MAX_FILES) {
        if (strcmp(dir->d_name, ".") == 0) continue;
        if (dir->d_name[0] == '.' && strcmp(dir->d_name, "..") != 0) continue;

        struct stat st;
        int is_dir = 0;
        if (stat(dir->d_name, &st) == 0 && S_ISDIR(st.st_mode)) {
            is_dir = 1;
        }

        snprintf(entries[total_entries].name, sizeof(entries[total_entries].name), "%s", dir->d_name);
        entries[total_entries].is_dir = is_dir;
        total_entries++;
    }
    closedir(d);

    qsort(entries, total_entries, sizeof(Entry), cmp_entries);
}

void abrir_archivo(const char *nombre) {
    memset(buf, 0, sizeof(buf));
    snprintf(current_file, sizeof(current_file), "%s", nombre);

    FILE *f = fopen(nombre, "r");
    if (f) {
        num_lines = 0;
        while (num_lines < MAX_LINES && fgets(buf[num_lines], MAX_COLS, f)) {
            int len = strlen(buf[num_lines]);
            while (len > 0 && (buf[num_lines][len - 1] == '\n' || buf[num_lines][len - 1] == '\r')) {
                buf[num_lines][--len] = '\0';
            }
            num_lines++;
        }
        fclose(f);
        if (num_lines == 0) num_lines = 1;
    } else {
        num_lines = 1;
    }

    cx = cy = row_offset = 0;
    snprintf(status_msg, sizeof(status_msg), " Editando: %s | Ctrl+S: Guardar | ESC: Menu GRUB", nombre);
    mode = 1;
}

void crear_archivo_nuevo(const char *nombre) {
    if (!nombre[0]) return;
    FILE *f = fopen(nombre, "a");
    if (f) fclose(f);
    cargar_archivos();
    abrir_archivo(nombre);
}

void crear_carpeta_nueva(const char *nombre) {
    if (!nombre[0]) return;
    if (mkdir(nombre, 0755) == 0) {
        snprintf(status_msg, sizeof(status_msg), " Carpeta creada: %s", nombre);
    } else {
        snprintf(status_msg, sizeof(status_msg), " Error al crear carpeta: %s", nombre);
    }
    cargar_archivos();
}

void borrar_entrada(int idx) {
    if (idx < 0 || idx >= total_entries) return;
    if (strcmp(entries[idx].name, "..") == 0) {
        snprintf(status_msg, sizeof(status_msg), " No se puede borrar '..'");
        return;
    }

    int ok = 0;
    if (entries[idx].is_dir) {
        ok = (rmdir(entries[idx].name) == 0);
        snprintf(status_msg, sizeof(status_msg), ok
            ? " Carpeta borrada: %s"
            : " Error: carpeta no vacia o sin permiso (%s)", entries[idx].name);
    } else {
        ok = (unlink(entries[idx].name) == 0);
        snprintf(status_msg, sizeof(status_msg), ok
            ? " Archivo borrado: %s"
            : " Error al borrar archivo: %s", entries[idx].name);
    }

    cargar_archivos();
    if (sel >= total_entries && total_entries > 0) sel = total_entries - 1;
}

void draw_text(SDL_Renderer *ren, TTF_Font *font, const char *text, int x, int y, SDL_Color fg) {
    if (!text || text[0] == '\0') return;
    SDL_Surface *surf = TTF_RenderText_Solid(font, text, fg);
    if (!surf) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
    SDL_Rect dst = { x, y, surf->w, surf->h };
    SDL_RenderCopy(ren, tex, NULL, &dst);
    SDL_FreeSurface(surf);
    SDL_DestroyTexture(tex);
}

void render_grub(SDL_Renderer *ren, TTF_Font *font) {
    SDL_Color fg = { 170, 170, 170, 255 };
    SDL_Color black = { 0, 0, 0, 255 };
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Color cyan = { 85, 255, 255, 255 };

    char cwd[256];
    if (!getcwd(cwd, sizeof(cwd))) strcpy(cwd, ".");

    draw_text(ren, font, "+------------------------------------------------------------------------------+", 0, 0, fg);
    draw_text(ren, font, "|                          RandyMarsh - v0.1                           |", 0, CHAR_H, fg);
    draw_text(ren, font, "+------------------------------------------------------------------------------+", 0, CHAR_H * 2, fg);

    int list_rows = 17;
    int start = 0;
    if (sel >= list_rows) start = sel - list_rows + 1;

    for (int i = 0; i < list_rows; i++) {
        int idx = start + i;
        int y = CHAR_H * (3 + i);
        draw_text(ren, font, "|", 0, y, fg);
        draw_text(ren, font, "|", (COLS - 1) * CHAR_W, y, fg);

        if (idx < total_entries) {
            char label[300];
            if (entries[idx].is_dir) {
                snprintf(label, sizeof(label), "[DIR] %s", entries[idx].name);
            } else {
                snprintf(label, sizeof(label), "      %s", entries[idx].name);
            }
            label[72] = '\0';

            if (idx == sel) {
                SDL_Rect bar = { CHAR_W, y, (COLS - 2) * CHAR_W, CHAR_H };
                SDL_SetRenderDrawColor(ren, 170, 170, 170, 255);
                SDL_RenderFillRect(ren, &bar);
                draw_text(ren, font, label, CHAR_W * 2, y, black);
            } else {
                draw_text(ren, font, label, CHAR_W * 2, y, entries[idx].is_dir ? cyan : white);
            }
        }
    }

    draw_text(ren, font, "+------------------------------------------------------------------------------+", 0, CHAR_H * 20, fg);

    char cwd_line[96];
    snprintf(cwd_line, sizeof(cwd_line), "| Ruta: %.70s", cwd);
    draw_text(ren, font, cwd_line, 0, CHAR_H * 21, fg);

    if (confirm_delete && total_entries > 0) {
        char ask[128];
        snprintf(ask, sizeof(ask), "| Borrar '%.45s'? [S] Si  [N/ESC] No", entries[sel].name);
        ask[79] = '\0';
        draw_text(ren, font, ask, 0, CHAR_H * 22, white);
    } else if (input_mode == 0) {
        draw_text(ren, font, "| [ENTER] Abrir [N] Archivo [K] Carpeta [D] Borrar [Q] Salir               |", 0, CHAR_H * 22, fg);
    } else {
        char prompt[180];
        snprintf(prompt, sizeof(prompt), "| %s: %.55s_",
                 input_mode == 1 ? "Nuevo archivo" : "Nueva carpeta", input_buf);
        draw_text(ren, font, prompt, 0, CHAR_H * 22, cyan);
    }

    char info_line[96];
    if (status_msg[0] != '\0') {
        snprintf(info_line, sizeof(info_line), "| %.76s", status_msg);
    } else {
        snprintf(info_line, sizeof(info_line), "| [BACKSPACE] Subir carpeta (..)                                               |");
    }
    info_line[79] = '\0';
    draw_text(ren, font, info_line, 0, CHAR_H * 23, fg);
    draw_text(ren, font, "+------------------------------------------------------------------------------+", 0, CHAR_H * 24, fg);
}

void render_editor(SDL_Renderer *ren, TTF_Font *font) {
    SDL_Color fg = { 200, 200, 200, 255 };
    SDL_Color black = { 0, 0, 0, 255 };

    if (cy < row_offset) row_offset = cy;
    if (cy >= row_offset + (ROWS - 1)) row_offset = cy - (ROWS - 2);

    for (int i = 0; i < ROWS - 1; i++) {
        int line_idx = i + row_offset;
        if (line_idx < num_lines) {
            char line_view[COLS + 1];
            strncpy(line_view, buf[line_idx], COLS);
            line_view[COLS] = '\0';
            draw_text(ren, font, line_view, 0, i * CHAR_H, fg);
        }
    }

    SDL_Rect cursor = { cx * CHAR_W, (cy - row_offset) * CHAR_H, CHAR_W, CHAR_H };
    SDL_SetRenderDrawColor(ren, 170, 170, 170, 200);
    SDL_RenderFillRect(ren, &cursor);

    SDL_Rect bar = { 0, (ROWS - 1) * CHAR_H, WIN_W, CHAR_H };
    SDL_SetRenderDrawColor(ren, 170, 170, 170, 255);
    SDL_RenderFillRect(ren, &bar);
    draw_text(ren, font, status_msg, 0, (ROWS - 1) * CHAR_H, black);
}

int main() {
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();

    SDL_Window *win = SDL_CreateWindow(
        "RandyMarsh - Code Editor",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIN_W, WIN_H, SDL_WINDOW_SHOWN
    );
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);

    TTF_Font *font = TTF_OpenFont("Px437_IBM_VGA8.ttf", 16);
    if (!font) {
        font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 14);
    }
    if (!font) {
        printf("No se encontro ninguna fuente .ttf\n");
        return 1;
    }

    cargar_archivos();
    SDL_StartTextInput();

    int running = 1;
    SDL_Event e;
    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = 0;
            } else if (mode == 0) {
                if (input_mode != 0) {
                    if (e.type == SDL_TEXTINPUT) {
                        size_t len = strlen(input_buf);
                        if (len + strlen(e.text.text) < sizeof(input_buf) - 1) {
                            strcat(input_buf, e.text.text);
                        }
                    } else if (e.type == SDL_KEYDOWN) {
                        SDL_Keycode k = e.key.keysym.sym;
                        if (k == SDLK_ESCAPE) {
                            input_mode = 0;
                            input_buf[0] = '\0';
                        } else if (k == SDLK_BACKSPACE) {
                            size_t len = strlen(input_buf);
                            if (len > 0) input_buf[len - 1] = '\0';
                        } else if (k == SDLK_RETURN) {
                            if (input_mode == 1) crear_archivo_nuevo(input_buf);
                            else if (input_mode == 2) crear_carpeta_nueva(input_buf);
                            input_mode = 0;
                            input_buf[0] = '\0';
                        }
                    }
                } else if (confirm_delete) {
                    if (e.type == SDL_KEYDOWN) {
                        SDL_Keycode k = e.key.keysym.sym;
                        if (k == SDLK_s) {
                            borrar_entrada(sel);
                            confirm_delete = 0;
                        } else if (k == SDLK_n || k == SDLK_ESCAPE) {
                            confirm_delete = 0;
                        }
                    }
                } else if (e.type == SDL_KEYDOWN) {
                    SDL_Keycode k = e.key.keysym.sym;
                    if (k == SDLK_UP && sel > 0) sel--;
                    else if (k == SDLK_DOWN && sel < total_entries - 1) sel++;
                    else if (k == SDLK_RETURN && total_entries > 0) {
                        status_msg[0] = '\0';
                        if (entries[sel].is_dir) {
                            if (chdir(entries[sel].name) == 0) cargar_archivos();
                        } else {
                            abrir_archivo(entries[sel].name);
                        }
                    } else if (k == SDLK_BACKSPACE) {
                        status_msg[0] = '\0';
                        if (chdir("..") == 0) cargar_archivos();
                    } else if (k == SDLK_d && total_entries > 0) {
                        if (strcmp(entries[sel].name, "..") != 0) {
                            confirm_delete = 1;
                        }
                    } else if (k == SDLK_n) {
                        status_msg[0] = '\0';
                        input_mode = 1;
                        input_buf[0] = '\0';
                    } else if (k == SDLK_k) {
                        status_msg[0] = '\0';
                        input_mode = 2;
                        input_buf[0] = '\0';
                    } else if (k == SDLK_q || k == SDLK_ESCAPE) {
                        running = 0;
                    }
                }
            } else {
                if (e.type == SDL_TEXTINPUT) {
                    int len = strlen(buf[cy]);
                    if (len < MAX_COLS - 2) {
                        memmove(&buf[cy][cx + 1], &buf[cy][cx], len - cx + 1);
                        buf[cy][cx] = e.text.text[0];
                        cx++;
                    }
                } else if (e.type == SDL_KEYDOWN) {
                    SDL_Keycode k = e.key.keysym.sym;
                    int ctrl = e.key.keysym.mod & KMOD_CTRL;
                    if (k == SDLK_ESCAPE) {
                        status_msg[0] = '\0';
                        cargar_archivos();
                        mode = 0;
                    } else if (ctrl && k == SDLK_s) {
                        FILE *out = fopen(current_file, "w");
                        if (out) {
                            for (int i = 0; i < num_lines; i++) fprintf(out, "%s\n", buf[i]);
                            fclose(out);
                            snprintf(status_msg, sizeof(status_msg), " [GUARDADO] %s (%d lineas) | ESC: Menu GRUB", current_file, num_lines);
                        }
                    } else if (k == SDLK_UP && cy > 0) {
                        cy--;
                        if (cx > (int)strlen(buf[cy])) cx = strlen(buf[cy]);
                    } else if (k == SDLK_DOWN && cy < num_lines - 1) {
                        cy++;
                        if (cx > (int)strlen(buf[cy])) cx = strlen(buf[cy]);
                    } else if (k == SDLK_LEFT) {
                        if (cx > 0) cx--;
                        else if (cy > 0) { cy--; cx = strlen(buf[cy]); }
                    } else if (k == SDLK_RIGHT) {
                        if (cx < (int)strlen(buf[cy])) cx++;
                        else if (cy < num_lines - 1) { cy++; cx = 0; }
                    } else if (k == SDLK_RETURN && num_lines < MAX_LINES) {
                        for (int i = num_lines; i > cy + 1; i--) strcpy(buf[i], buf[i - 1]);
                        strcpy(buf[cy + 1], &buf[cy][cx]);
                        buf[cy][cx] = '\0';
                        num_lines++;
                        cy++;
                        cx = 0;
                    } else if (k == SDLK_BACKSPACE) {
                        if (cx > 0) {
                            int len = strlen(buf[cy]);
                            memmove(&buf[cy][cx - 1], &buf[cy][cx], len - cx + 1);
                            cx--;
                        } else if (cy > 0) {
                            int prev_len = strlen(buf[cy - 1]);
                            if (prev_len + strlen(buf[cy]) < MAX_COLS - 1) {
                                strcat(buf[cy - 1], buf[cy]);
                                for (int i = cy; i < num_lines - 1; i++) strcpy(buf[i], buf[i + 1]);
                                buf[num_lines - 1][0] = '\0';
                                num_lines--;
                                cy--;
                                cx = prev_len;
                            }
                        }
                    }
                }
            }
        }

        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);

        if (mode == 0) render_grub(ren, font);
        else render_editor(ren, font);

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_StopTextInput();
    TTF_CloseFont(font);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
