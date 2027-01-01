/*
 * Control shell on the single USB CDC interface.
 *
 * Commands (one per line, terminated by CR or LF):
 *   set_mux <0-3>
 *   reset_mux
 *   set_neopix <colour>   colour is 0xRRGGBB or 8-bit binary RRRGGGBB
 *   reset_neopix
 *   help
 *
 * Every non-empty line is answered with "OK\r\n" or "ERROR\r\n".
 */

#include "dirtyJtagConfig.h"

#if CTRL_SHELL_EN

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "tusb.h"
#include "ctrl_hw.h"
#include "cdc_shell.h"

#define SHELL_LINE_MAX 128
#define SHELL_MAX_TOKENS 4

typedef bool (*shell_handler_t)(int argc, char **argv);

typedef struct {
    const char *verb;
    shell_handler_t handler;
} shell_command_t;

static void shell_write(const char *str) {
    tud_cdc_write_str(str);
    tud_cdc_write_flush();
}

static void shell_ok(void) {
    shell_write("OK\r\n");
}

static void shell_error(void) {
    shell_write("ERROR\r\n");
}

static bool parse_channel(const char *s, uint8_t *ch) {
    if (s == NULL || *s == '\0') {
        return false;
    }

    uint32_t value = 0;
    for (const char *p = s; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        value = value * 10u + (uint32_t)(*p - '0');
        if (value > 3u) {
            return false;
        }
    }

    *ch = (uint8_t)value;
    return true;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parse_neopix_hex(const char *s, uint32_t *rgb) {
    if (strlen(s) != 8 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        return false;
    }

    uint32_t value = 0;
    for (int i = 2; i < 8; i++) {
        int nibble = hex_nibble(s[i]);
        if (nibble < 0) {
            return false;
        }
        value = (value << 4) | (uint32_t)nibble;
    }

    *rgb = value;
    return true;
}

static bool parse_neopix_rgb332(const char *s, uint32_t *rgb) {
    if (strlen(s) != 8) {
        return false;
    }

    uint32_t bits = 0;
    for (int i = 0; i < 8; i++) {
        if (s[i] != '0' && s[i] != '1') {
            return false;
        }
        bits = (bits << 1) | (uint32_t)(s[i] - '0');
    }

    uint8_t r3 = (uint8_t)((bits >> 5) & 0x7);
    uint8_t g3 = (uint8_t)((bits >> 2) & 0x7);
    uint8_t b2 = (uint8_t)(bits & 0x3);

    uint8_t r = (uint8_t)((r3 << 5) | (r3 << 2) | (r3 >> 1));
    uint8_t g = (uint8_t)((g3 << 5) | (g3 << 2) | (g3 >> 1));
    uint8_t b = (uint8_t)((b2 << 6) | (b2 << 4) | (b2 << 2) | b2);

    *rgb = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    return true;
}

static bool parse_neopix_colour(const char *s, uint32_t *rgb) {
    if (s == NULL) {
        return false;
    }

    if (parse_neopix_rgb332(s, rgb)) {
        return true;
    }
    return parse_neopix_hex(s, rgb);
}

static bool cmd_set_mux(int argc, char **argv) {
    if (argc != 2) {
        return false;
    }

    uint8_t ch;
    if (!parse_channel(argv[1], &ch)) {
        return false;
    }

    return ctrl_set_mux(ch);
}

static bool cmd_reset_mux(int argc, char **argv) {
    (void)argv;
    if (argc != 1) {
        return false;
    }
    ctrl_reset_mux();
    return true;
}

static bool cmd_set_neopix(int argc, char **argv) {
    if (argc != 2) {
        return false;
    }

    uint32_t rgb;
    if (!parse_neopix_colour(argv[1], &rgb)) {
        return false;
    }

    ctrl_set_neopix(rgb);
    return true;
}

static bool cmd_reset_neopix(int argc, char **argv) {
    (void)argv;
    if (argc != 1) {
        return false;
    }
    ctrl_reset_neopix();
    return true;
}

static bool cmd_help(int argc, char **argv) {
    (void)argv;
    if (argc != 1) {
        return false;
    }

    shell_write("commands:\r\n");
    shell_write("  set_mux <0-3>\r\n");
    shell_write("  reset_mux\r\n");
    shell_write("  set_neopix <0xRRGGBB|RRRGGGBB>\r\n");
    shell_write("  reset_neopix\r\n");
    shell_write("  help\r\n");
    return true;
}

static const shell_command_t shell_commands[] = {
    { "set_mux",      cmd_set_mux },
    { "reset_mux",    cmd_reset_mux },
    { "set_neopix",   cmd_set_neopix },
    { "reset_neopix", cmd_reset_neopix },
    { "help",         cmd_help },
};

#define SHELL_NUM_COMMANDS (sizeof(shell_commands) / sizeof(shell_commands[0]))

static int tokenize(char *line, char **tokens, int max_tokens) {
    int count = 0;
    char *p = line;

    while (*p != '\0') {
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            break;
        }

        if (count >= max_tokens) {
            return -1;
        }

        tokens[count++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t') {
            p++;
        }
        if (*p != '\0') {
            *p++ = '\0';
        }
    }

    return count;
}

static void shell_dispatch(char *line) {
    char *tokens[SHELL_MAX_TOKENS];
    int argc = tokenize(line, tokens, SHELL_MAX_TOKENS);
    if (argc <= 0) {
        shell_error();
        return;
    }

    for (size_t i = 0; i < SHELL_NUM_COMMANDS; i++) {
        if (strcmp(tokens[0], shell_commands[i].verb) == 0) {
            if (shell_commands[i].handler(argc, tokens)) {
                shell_ok();
            } else {
                shell_error();
            }
            return;
        }
    }

    shell_error();
}

void cdc_shell_task(void) {
    static char line_buf[SHELL_LINE_MAX];
    static size_t line_len = 0;
    static bool line_overflow = false;
    static bool last_was_cr = false;

    uint8_t rx_buf[64];
    while (tud_cdc_available()) {
        uint32_t count = tud_cdc_read(rx_buf, sizeof(rx_buf));
        if (count == 0) {
            break;
        }

        for (uint32_t i = 0; i < count; i++) {
            char c = (char)rx_buf[i];

            if (c == '\r' || c == '\n') {
                if (c == '\n' && last_was_cr) {
                    last_was_cr = false;
                    continue;
                }
                last_was_cr = (c == '\r');

                if (line_overflow) {
                    shell_error();
                } else if (line_len > 0) {
                    line_buf[line_len] = '\0';
                    shell_dispatch(line_buf);
                }

                line_len = 0;
                line_overflow = false;
            } else {
                last_was_cr = false;
                if (line_len < (SHELL_LINE_MAX - 1)) {
                    line_buf[line_len++] = c;
                } else {
                    line_overflow = true;
                }
            }
        }
    }
}

#endif
