#include <stdint.h>
#include <stddef.h>

#ifdef __x86_64__
#define BITS "64 bit"
#else
#define BITS "32 bit"
#endif

static volatile uint16_t *const vga = (uint16_t *)0xB8000;
static int row, col;

static inline uint8_t inb(uint16_t p) {
    uint8_t v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(p));
    return v;
}
static inline void outb(uint16_t p, uint8_t v) {
    __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(p));
}

static void clear(void) {
    for (int i = 0; i < 80 * 25; i++) vga[i] = 0x1F00 | ' ';
    row = 1;                    /* la riga 0 e' dell'orologio */
    col = 0;
}

static void putc(char c) {
    if (c == '\n') { col = 0; row++; }
    else if (c == '\b') { if (col > 2) vga[row * 80 + --col] = 0x1F00 | ' '; }
    else {
        vga[row * 80 + col] = 0x1F00 | (uint8_t)c;
        if (++col == 80) { col = 0; row++; }
    }
    if (row == 25) {            /* scorrimento */
        for (int i = 80; i < 80 * 24; i++) vga[i] = vga[i + 80];
        for (int i = 80 * 24; i < 80 * 25; i++) vga[i] = 0x1F00 | ' ';
        row = 24;
    }
}

static void print(const char *s) { while (*s) putc(*s++); }

static int streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static void at(int r, int c, const char *s, uint8_t attr) {
    while (*s) vga[r * 80 + c++] = (uint16_t)(attr << 8) | (uint8_t)*s++;
}

/* Blu #0078D7 (schermata blu di Windows 10); valori DAC da 0 a 63 */
static void set_blue(void) {
    outb(0x3C8, 1);
    outb(0x3C9, 0);
    outb(0x3C9, 30);
    outb(0x3C9, 53);
}

static void hide_cursor(void) {
    outb(0x3D4, 0x0A);
    outb(0x3D5, 0x20);
}

/* Timer PIT: un giro completo del contatore dura circa 55 ms */
static uint16_t pit_read(void) {
    outb(0x43, 0x00);
    uint8_t lo = inb(0x40);
    return lo | (inb(0x40) << 8);
}

static void wait_ticks(int n) {
    uint16_t last = pit_read();
    while (n) {
        uint16_t now = pit_read();
        if (now > last) n--;
        last = now;
    }
}

static inline void outw(uint16_t p, uint16_t v) {
    __asm__ volatile("outw %0, %1" : : "a"(v), "Nd"(p));
}

/* ---------- Suoni (speaker del PC, canale 2 del PIT) ---------- */
static void beep(int hz, int ticks) {
    uint16_t d = 1193182 / hz;
    outb(0x43, 0xB6);
    outb(0x42, d & 0xFF);
    outb(0x42, d >> 8);
    outb(0x61, inb(0x61) | 3);
    wait_ticks(ticks);
    outb(0x61, inb(0x61) & ~3);
}

static void jingle(void) { beep(523, 3); beep(659, 3); beep(784, 5); }

/* Schermata con scritta e barra di avanzamento */
static void animation(const char *msg) {
    clear();
    at(10, 37, "MiniOS", 0x1F);
    int len = 0;
    while (msg[len]) len++;
    at(16, (80 - len) / 2, msg, 0x1F);
    for (int i = 0; i < 40; i++) at(13, 20 + i, "\xB0", 0x1F);
    for (int i = 0; i < 40; i++) {
        at(13, 20 + i, "\xDB", 0x1F);
        wait_ticks(1);
    }
    wait_ticks(8);
}

static void restart(void) {
    animation("Riavvio in corso...");
    outb(0x64, 0xFE);
}

static void shutdown(void) {
    animation("Arresto in corso...");
    beep(784, 3); beep(523, 5);
    outw(0x604, 0x2000);        /* QEMU */
    outw(0x4004, 0x3400);       /* VirtualBox */
    wait_ticks(10);

    /* PC vero: senza ACPI si spegne a mano */
    outb(0x3C8, 1);
    outb(0x3C9, 0); outb(0x3C9, 0); outb(0x3C9, 0);
    for (int i = 0; i < 80 * 25; i++) vga[i] = 0x1F00 | ' ';
    at(12, 20, "Ora e' possibile spegnere il computer.", 0x1E);
    for (;;) __asm__ volatile("cli; hlt");
}

/* Orologio hardware (CMOS) */
static uint8_t cmos(uint8_t reg) {
    outb(0x70, reg);
    return inb(0x71);
}

static void draw_clock(void) {
    static uint8_t last = 0xFF;
    if (cmos(0x0A) & 0x80) return;          /* aggiornamento in corso */
    uint8_t s = cmos(0x00);
    if (s == last) return;
    last = s;
    uint8_t m = cmos(0x02), h = cmos(0x04), fmt = cmos(0x0B);
    uint8_t pm = h & 0x80;
    h &= 0x7F;
    if (!(fmt & 0x04)) {                    /* da BCD a binario */
        s = (s >> 4) * 10 + (s & 15);
        m = (m >> 4) * 10 + (m & 15);
        h = (h >> 4) * 10 + (h & 15);
    }
    if (!(fmt & 0x02)) h = h % 12 + (pm ? 12 : 0);
    char t[9] = { '0' + h / 10, '0' + h % 10, ':',
                  '0' + m / 10, '0' + m % 10, ':',
                  '0' + s / 10, '0' + s % 10, 0 };
    at(0, 71, t, 0x71);
}

static void title_bar(void) {
    for (int i = 0; i < 80; i++) at(0, i, " ", 0x71);
    at(0, 1, "MiniOS", 0x71);
}

static int clock_on = 1;

/* Tastiera PS/2 in polling, layout US */
static char getc(void) {
    static const char map[58] =
        "\0\0331234567890-=\b\tqwertyuiop[]\n\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
    for (;;) {
        if (clock_on) draw_clock();
        if (!(inb(0x64) & 1)) continue;
        uint8_t sc = inb(0x60);
        if (sc < sizeof map && map[sc]) return map[sc];
    }
}

/* Schermata blu in stile Windows Me */
static void bsod(const char *cmd) {
    static uint16_t backup[80 * 25];
    for (int i = 0; i < 80 * 25; i++) { backup[i] = vga[i]; vga[i] = 0x1F00 | ' '; }
    outb(0x3C8, 1);                     /* blu scuro #0000AA */
    outb(0x3C9, 0); outb(0x3C9, 0); outb(0x3C9, 42);

    at(7, 36, " MiniOS ", 0x71);
    at(9, 8, "Si e' verificata un'eccezione irreversibile 0E nel modulo SHELL.", 0x1F);
    at(10, 8, "Comando non riconosciuto: ", 0x1F);
    at(10, 34, cmd, 0x1F);
    at(12, 8, "*  Premere un tasto per terminare il comando errato.", 0x1F);
    at(13, 8, "*  Scrivere 'help' per vedere i comandi disponibili.", 0x1F);
    at(16, 24, "Premere un tasto per continuare _", 0x1F);

    beep(220, 8);
    clock_on = 0;
    getc();
    clock_on = 1;

    set_blue();
    for (int i = 0; i < 80 * 25; i++) vga[i] = backup[i];
}

/* ---------- SNAKE ---------- */
#define W 78                    /* campo: colonne 1..78, righe 2..23 */
#define H 22

static uint32_t seed;
static uint32_t rnd(void) {
    seed = seed * 1103515245u + 12345u;
    return seed >> 16;
}

static void cell(int x, int y, char ch, uint8_t attr) {
    vga[(y + 2) * 80 + x + 1] = (uint16_t)(attr << 8) | (uint8_t)ch;
}

/* Una partita: restituisce 1 per rigiocare, 0 per uscire */
static int play(void) {
    static uint16_t body[W * H];            /* coda circolare */
    static uint8_t used[W * H];
    int head = 2, tail = 0, len = 3, score = 0;
    int dx = 1, dy = 0, ndx = 1, ndy = 0;

    for (int i = 80; i < 80 * 25; i++) vga[i] = 0x1F00 | ' ';
    for (int c = 0; c < 80; c++) { at(1, c, "\xDB", 0x17); at(24, c, "\xDB", 0x17); }
    for (int r = 2; r < 24; r++) { at(r, 0, "\xDB", 0x17); at(r, 79, "\xDB", 0x17); }
    for (int i = 0; i < W * H; i++) used[i] = 0;
    for (int i = 0; i < 3; i++) {
        body[i] = 11 * W + 10 + i;
        used[body[i]] = 1;
        cell(10 + i, 11, '\xDB', 0x1A);
    }
    at(0, 10, "SNAKE  frecce/WASD, Esc esce   Punti: 0   ", 0x71);

    int food = -1;
    for (;;) {
        if (food < 0) {                     /* nuova mela in una casella libera */
            do food = rnd() % (W * H); while (used[food]);
            cell(food % W, food / W, '\x04', 0x1E);
        }
        for (int t = 0; t < 2; t++) {       /* velocita': 2 tick per passo */
            wait_ticks(1);
            while (inb(0x64) & 1) {
                uint8_t sc = inb(0x60);
                if (sc == 0x01) return 0;
                if ((sc == 0x48 || sc == 0x11) && !dy) { ndx = 0; ndy = -1; }
                if ((sc == 0x50 || sc == 0x1F) && !dy) { ndx = 0; ndy = 1; }
                if ((sc == 0x4B || sc == 0x1E) && !dx) { ndx = -1; ndy = 0; }
                if ((sc == 0x4D || sc == 0x20) && !dx) { ndx = 1; ndy = 0; }
            }
        }
        draw_clock();
        dx = ndx; dy = ndy;
        int x = body[head] % W + dx, y = body[head] / W + dy;
        if (x < 0 || x >= W || y < 0 || y >= H) break;
        int next = y * W + x;
        if (next != food) {                 /* avanza: libera la coda */
            used[body[tail]] = 0;
            cell(body[tail] % W, body[tail] / W, ' ', 0x1F);
            tail = (tail + 1) % (W * H);
        }
        if (used[next]) break;
        head = (head + 1) % (W * H);
        body[head] = next;
        used[next] = 1;
        cell(x, y, '\xDB', 0x1A);
        if (next == food) {
            food = -1;
            len++;
            score += 10;
            beep(988, 1);
            char n[6];
            int v = score;
            for (int i = 4; i >= 0; i--) { n[i] = '0' + v % 10; v /= 10; }
            n[5] = 0;
            at(0, 49, n, 0x71);
            if (len == W * H) break;
        }
    }

    at(12, 30, "     GAME OVER      ", 0x4F);
    at(13, 30, " R rigioca  Esc esce", 0x4F);
    for (;;) {
        draw_clock();
        if (!(inb(0x64) & 1)) continue;
        uint8_t sc = inb(0x60);
        if (sc == 0x13) return 1;
        if (sc == 0x01) return 0;
    }
}

static void snake(void) {
    static uint16_t backup[80 * 25];
    for (int i = 0; i < 80 * 25; i++) backup[i] = vga[i];
    seed ^= pit_read() ^ (cmos(0x00) << 16);
    while (play()) { }
    for (int i = 0; i < 80 * 25; i++) vga[i] = backup[i];
}

/* ---------- File in memoria (si perdono allo spegnimento) ---------- */
#define NFILES 16
static struct { char name[12]; char text[46]; } files[NFILES];

/* Se cmd inizia con "word ", restituisce il resto */
static const char *arg(const char *cmd, const char *word) {
    while (*word) if (*cmd++ != *word++) return 0;
    return *cmd == ' ' ? cmd + 1 : 0;
}

static int find_file(const char *name) {
    for (int i = 0; i < NFILES; i++)
        if (files[i].name[0] && streq(files[i].name, name)) return i;
    return -1;
}

static void ls(void) {
    int n = 0;
    for (int i = 0; i < NFILES; i++)
        if (files[i].name[0]) { print(files[i].name); putc('\n'); n++; }
    if (!n) print("nessun file\n");
}

static void write_file(const char *a) {
    char name[12];
    int n = 0;
    while (*a && *a != ' ' && n < 11) name[n++] = *a++;
    name[n] = 0;
    if (!n || (*a && *a != ' ')) { print("uso: scrivi nome testo (nome max 11)\n"); return; }
    if (*a == ' ') a++;
    int i = find_file(name);
    for (int k = 0; i < 0 && k < NFILES; k++) if (!files[k].name[0]) i = k;
    if (i < 0) { print("memoria piena\n"); return; }
    for (int k = 0; k <= n; k++) files[i].name[k] = name[k];
    int k = 0;
    while (*a && k < 45) files[i].text[k++] = *a++;
    files[i].text[k] = 0;
    print("salvato\n");
}

static void file_cmd(const char *name, int del) {
    int i = find_file(name);
    if (i < 0) print("file non trovato\n");
    else if (del) { files[i].name[0] = 0; print("cancellato\n"); }
    else { print(files[i].text); putc('\n'); }
}

/* ---------- GUI: VGA 320x200 a 256 colori + mouse PS/2 ---------- */
enum { BLACK, WHITE, BLUE, GRAY, DGRAY, NAVY, YELLOW, RED };

static uint8_t back[320 * 200];
static uint8_t font[256 * 32];          /* copia del font della modalita' testo */

typedef struct { uint8_t misc, seq[5], crtc[25], gc[9], ac[21]; } Mode;

static const Mode mode13 = {
    0x63,
    {0x03, 0x01, 0x0F, 0x00, 0x0E},
    {0x5F,0x4F,0x50,0x82,0x54,0x80,0xBF,0x1F,0x00,0x41,0x00,0x00,0x00,
     0x00,0x00,0x00,0x9C,0x0E,0x8F,0x28,0x40,0x96,0xB9,0xA3,0xFF},
    {0x00,0x00,0x00,0x00,0x00,0x40,0x05,0x0F,0xFF},
    {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0x41,0x00,0x0F,0x00,0x00}
};

static uint8_t rd(uint16_t port, uint8_t i) { outb(port, i); return inb(port + 1); }
static void wr(uint16_t port, uint8_t i, uint8_t v) { outb(port, i); outb(port + 1, v); }

static void save_mode(Mode *m) {
    m->misc = inb(0x3CC);
    for (int i = 0; i < 5; i++)  m->seq[i] = rd(0x3C4, i);
    for (int i = 0; i < 25; i++) m->crtc[i] = rd(0x3D4, i);
    for (int i = 0; i < 9; i++)  m->gc[i] = rd(0x3CE, i);
    for (int i = 0; i < 21; i++) {
        inb(0x3DA); outb(0x3C0, i); m->ac[i] = inb(0x3C1);
    }
    inb(0x3DA); outb(0x3C0, 0x20);
}

static void set_mode(const Mode *m) {
    outb(0x3C2, m->misc);
    for (int i = 0; i < 5; i++) wr(0x3C4, i, m->seq[i]);
    wr(0x3D4, 0x11, rd(0x3D4, 0x11) & 0x7F);        /* sblocca il CRTC */
    for (int i = 0; i < 25; i++) wr(0x3D4, i, m->crtc[i]);
    for (int i = 0; i < 9; i++)  wr(0x3CE, i, m->gc[i]);
    for (int i = 0; i < 21; i++) { inb(0x3DA); outb(0x3C0, i); outb(0x3C0, m->ac[i]); }
    inb(0x3DA); outb(0x3C0, 0x20);
}

/* Il font sta nel piano 2 della memoria video: va salvato e ripristinato */
static void font_copy(int restore) {
    uint8_t s2 = rd(0x3C4, 2), s4 = rd(0x3C4, 4);
    uint8_t g4 = rd(0x3CE, 4), g5 = rd(0x3CE, 5), g6 = rd(0x3CE, 6);
    wr(0x3C4, 2, 0x04); wr(0x3C4, 4, 0x07);
    wr(0x3CE, 4, 0x02); wr(0x3CE, 5, 0x00); wr(0x3CE, 6, 0x04);
    volatile uint8_t *mem = (uint8_t *)0xA0000;
    for (int i = 0; i < 256 * 32; i++) {
        if (restore) mem[i] = font[i];
        else font[i] = mem[i];
    }
    wr(0x3C4, 2, s2); wr(0x3C4, 4, s4);
    wr(0x3CE, 4, g4); wr(0x3CE, 5, g5); wr(0x3CE, 6, g6);
}

static void rect(int x, int y, int w, int h, uint8_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && i < 320 && j >= 0 && j < 200) back[j * 320 + i] = c;
}

static void text(int x, int y, const char *s, uint8_t c) {
    for (; *s; s++, x += 8)
        for (int j = 0; j < 16; j++)
            for (int i = 0; i < 8; i++)
                if (font[(uint8_t)*s * 32 + j] & (0x80 >> i)) rect(x + i, y + j, 1, 1, c);
}

static void icon(int y, const char *label, uint8_t c) {
    rect(22, y, 24, 20, WHITE);
    rect(25, y + 3, 18, 14, c);
    text(34 - 4 * (label[1] ? (label[2] ? (label[3] ? 4 : 3) : 2) : 1), y + 21, label, WHITE);
}

static int win, wx = 90, wy = 35;       /* 0 = chiusa, 1 = info, 2 = file */

static void draw_desktop(int mx, int my) {
    rect(0, 0, 320, 200, BLUE);
    icon(8, "Info", NAVY);
    icon(52, "File", YELLOW);
    icon(96, "Esci", RED);

    rect(0, 182, 320, 18, GRAY);
    text(6, 183, "MiniOS", BLACK);
    uint8_t h = cmos(0x04), m = cmos(0x02);        /* formato BCD */
    char t[6] = { '0' + (h >> 4 & 7), '0' + (h & 15), ':',
                  '0' + (m >> 4), '0' + (m & 15), 0 };
    text(274, 183, t, BLACK);

    if (win) {
        rect(wx, wy, 200, 112, GRAY);
        rect(wx + 2, wy + 2, 196, 16, NAVY);
        text(wx + 6, wy + 2, win == 1 ? "Informazioni" : "File", WHITE);
        rect(wx + 182, wy + 3, 14, 14, RED);
        text(wx + 185, wy + 2, "x", WHITE);
        if (win == 1) {
            text(wx + 8, wy + 28, "MiniOS 0.1 " BITS, BLACK);
            text(wx + 8, wy + 46, "Scritto in ASM e C", BLACK);
            text(wx + 8, wy + 64, "Ciao Miki!", BLACK);
        } else {
            int n = 0;
            for (int i = 0; i < NFILES && n < 5; i++)
                if (files[i].name[0]) text(wx + 8, wy + 24 + 17 * n++, files[i].name, BLACK);
            if (!n) text(wx + 8, wy + 28, "nessun file", DGRAY);
        }
    }

    static const char *arrow[12] = {
        "X", "XX", "X.X", "X..X", "X...X", "X....X",
        "X.....X", "X......X", "X...XXXX", "X.XX.X", "XX  X.X", "     XX" };
    for (int j = 0; j < 12; j++)
        for (int i = 0; arrow[j][i]; i++)
            if (arrow[j][i] != ' ')
                rect(mx + i, my + j, 1, 1, arrow[j][i] == 'X' ? BLACK : WHITE);

    volatile uint8_t *fb = (uint8_t *)0xA0000;
    for (int i = 0; i < 320 * 200; i++) fb[i] = back[i];
}

static void ps2_wait(void) { for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) { } }
static void ps2_cmd(uint8_t c) { ps2_wait(); outb(0x64, c); }
static void ps2_data(uint8_t d) { ps2_wait(); outb(0x60, d); }
static void mouse_cmd(uint8_t c) {
    ps2_cmd(0xD4); ps2_data(c);
    wait_ticks(2);
    while (inb(0x64) & 1) inb(0x60);        /* scarta la risposta */
}

static void mouse_on(int on) {
    if (on) {
        ps2_cmd(0xA8);
        while (inb(0x64) & 1) inb(0x60);
        mouse_cmd(0xF6);
        mouse_cmd(0xF4);
    } else {
        mouse_cmd(0xF5);
        ps2_cmd(0xA7);
    }
}

/* Mouse assoluto di QEMU (protocollo "vmmouse"): posizione, non spostamenti */
#define VM_MAGIC 0x564D5868u
static uint32_t vm(uint32_t cmd, uint32_t *b, uint32_t *c) {
    uint32_t a = VM_MAGIC, d = 0x5658;
    __asm__ volatile("inl %%dx, %%eax" : "+a"(a), "+b"(*b), "+c"(cmd), "+d"(d));
    *c = cmd;
    return a;
}

static uint32_t vm_cmd(uint32_t cmd, uint32_t arg) {
    uint32_t b = arg, c;
    return vm(cmd, &b, &c);
}

static int vmmouse_on(void) {
    uint32_t b = ~VM_MAGIC, c;
    vm(10, &b, &c);
    if (b != VM_MAGIC) return 0;            /* non disponibile */
    vm_cmd(41, 0x45414552);                 /* abilita */
    if (!(vm_cmd(40, 0) & 0xFFFF)) return 0;
    vm_cmd(39, 1);                          /* legge l'identificativo */
    vm_cmd(41, 0x53424152);                 /* modo assoluto */
    return 1;
}

static void gui(void) {
    static uint16_t screen[80 * 25];
    static uint8_t pal[768];
    static const uint8_t colors[8][3] = {   /* valori 0-63 */
        {0,0,0}, {63,63,63}, {0,30,53}, {48,48,48},
        {24,24,24}, {0,0,32}, {63,52,8}, {50,8,8} };
    Mode textmode;

    for (int i = 0; i < 80 * 25; i++) screen[i] = vga[i];
    save_mode(&textmode);
    outb(0x3C7, 0);
    for (int i = 0; i < 768; i++) pal[i] = inb(0x3C9);
    font_copy(0);
    set_mode(&mode13);
    outb(0x3C8, 0);
    for (int i = 0; i < 8; i++)
        for (int k = 0; k < 3; k++) outb(0x3C9, colors[i][k]);
    mouse_on(1);

    int absolute = vmmouse_on();
    int mx = 160, my = 100, n = 0, was = 0, drag = 0, ox = 0, oy = 0, quit = 0;
    uint8_t p[3], minute = 0xFF;
    win = 0;
    while (!quit) {
        int redraw = 0, left = was, key_click = 0;
        uint8_t m = cmos(0x02);
        if (m != minute) { minute = m; redraw = 1; }

        uint8_t st = inb(0x64);
        if (st & 1) {
            uint8_t b = inb(0x60);
            if (!(st & 0x20)) {                     /* tastiera */
                if (b == 0x01) break;               /* Esc */
                if (b == 0x48) my = my > 8 ? my - 8 : 0;        /* frecce */
                if (b == 0x50) my = my < 191 ? my + 8 : 199;
                if (b == 0x4B) mx = mx > 8 ? mx - 8 : 0;
                if (b == 0x4D) mx = mx < 311 ? mx + 8 : 319;
                if (b == 0x1C || b == 0x39) key_click = 1;      /* Invio, spazio */
                redraw = 1;
            } else if (!absolute && (n || (b & 0x08))) {    /* mouse PS/2 */
                p[n++] = b;
                if (n == 3) {
                    n = 0;
                    mx += p[1] - ((p[0] << 4) & 0x100);
                    my -= p[2] - ((p[0] << 3) & 0x100);
                    mx = mx < 0 ? 0 : mx > 319 ? 319 : mx;
                    my = my < 0 ? 0 : my > 199 ? 199 : my;
                    left = p[0] & 1;
                    redraw = 1;
                }
            }
        }
        if (absolute) {
            uint32_t avail = vm_cmd(40, 0);
            if ((avail >> 16) != 0xFFFF && (avail & 0xFFFF) >= 4) {
                uint32_t x = 4, y;
                uint32_t buttons = vm(39, &x, &y);
                mx = (x & 0xFFFF) * 320 >> 16;
                my = (y & 0xFFFF) * 200 >> 16;
                left = (buttons & 0x20) != 0;
                redraw = 1;
            }
        }

        if ((left && !was) || key_click) {          /* clic */
            int inside = win && mx >= wx && mx < wx + 200 && my >= wy && my < wy + 112;
            if (inside) {
                if (my < wy + 18) {
                    if (mx >= wx + 182) win = 0;
                    else if (!key_click) { drag = 1; ox = mx - wx; oy = my - wy; }
                }
            } else if (mx >= 18 && mx < 52) {
                if (my >= 8 && my < 45) win = 1;
                else if (my >= 52 && my < 89) win = 2;
                else if (my >= 96 && my < 133) quit = 1;
            }
        }
        if (!left) drag = 0;
        if (drag) {                             /* la finestra resta sullo schermo */
            wx = mx - ox < 0 ? 0 : mx - ox > 120 ? 120 : mx - ox;
            wy = my - oy < 0 ? 0 : my - oy > 70 ? 70 : my - oy;
        }
        was = left;

        if (redraw) draw_desktop(mx, my);
    }

    if (absolute) vm_cmd(41, 0xF5);
    mouse_on(0);
    set_mode(&textmode);
    font_copy(1);
    outb(0x3C8, 0);
    for (int i = 0; i < 768; i++) outb(0x3C9, pal[i]);
    for (int i = 0; i < 80 * 25; i++) vga[i] = screen[i];
}

static void run(const char *cmd) {
    const char *a;
    if (streq(cmd, "help"))        print("comandi: help, gui, snake, clear, ciao, ver, reboot, shutdown\n         beep, ls, scrivi, leggi, cancella\n");
    else if (streq(cmd, "clear"))  { clear(); title_bar(); }
    else if (streq(cmd, "ciao"))   print("Ciao Miki!\n");
    else if (streq(cmd, "snake"))  snake();
    else if (streq(cmd, "gui"))    gui();
    else if (streq(cmd, "ls"))     ls();
    else if ((a = arg(cmd, "scrivi")))   write_file(a);
    else if ((a = arg(cmd, "leggi")))    file_cmd(a, 0);
    else if ((a = arg(cmd, "cancella"))) file_cmd(a, 1);
    else if (streq(cmd, "beep"))   jingle();
    else if (streq(cmd, "ver"))    print("MiniOS 0.1 (" BITS ")\n");
    else if (streq(cmd, "reboot")) restart();
    else if (streq(cmd, "shutdown") || streq(cmd, "spegni")) shutdown();
    else if (*cmd)                 bsod(cmd);
}

void kmain(void) {
    char line[46];
    size_t n = 0;
    set_blue();
    outb(0x43, 0x34);           /* PIT canale 0, modo 2 */
    outb(0x40, 0);
    outb(0x40, 0);
    hide_cursor();
    animation("Avvio in corso...");
    jingle();
    clear();
    title_bar();
    print("MiniOS 0.1 (" BITS ") - scrivi 'help'\n> ");
    for (;;) {
        char c = getc();
        if (c == '\n') {
            putc('\n');
            line[n] = 0;
            run(line);
            n = 0;
            print("> ");
        } else if (c == '\b') {
            if (n) { n--; putc('\b'); }
        } else if (c >= ' ' && n < sizeof line - 1) {
            line[n++] = c;
            putc(c);
        }
    }
}
