#ifndef UI_THEME_H
#define UI_THEME_H

/*
 * Colourful console theme using ANSI colour codes.
 * Works in Windows Terminal, Windows 10/11 console, VS Code terminal and Linux.
 * To switch colours off, compile with -DNO_COLOR or run:  inventory --no-color
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
#  include <windows.h>
#  ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#    define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#  endif
#endif

#define UI_WIDTH 57

/* Colour codes (256-colour palette) */
#define UI_RESET     "\033[0m"
#define UI_BG        "\033[48;5;17m"            /* deep navy background */
#define UI_FG        "\033[38;5;255m"           /* near-white text      */
#define UI_THEME     UI_BG UI_FG

#define UI_BAR_MAIN  "\033[1;38;5;231;48;5;93m"   /* white on purple  */
#define UI_BAR_SUB   "\033[1;38;5;16;48;5;51m"    /* black on cyan    */
#define UI_BAR_PRD   "\033[1;38;5;16;48;5;46m"    /* black on green   */
#define UI_BAR_SUP   "\033[1;38;5;16;48;5;214m"   /* black on orange  */
#define UI_BAR_PUR   "\033[1;38;5;231;48;5;33m"   /* white on blue    */
#define UI_BAR_SAL   "\033[1;38;5;231;48;5;196m"  /* white on red     */
#define UI_BAR_STK   "\033[1;38;5;16;48;5;226m"   /* black on yellow  */
#define UI_BAR_REP   "\033[1;38;5;231;48;5;165m"  /* white on magenta */

#define UI_GOLD      "\033[1;38;5;220m"
#define UI_CYAN      "\033[1;38;5;51m"
#define UI_GREEN     "\033[1;38;5;82m"
#define UI_RED       "\033[1;38;5;203m"
#define UI_PINK      "\033[1;38;5;213m"

static int ui_enabled = 1;

/* Prints a full-width coloured bar with centred text. */
static void ui_bar(const char *barColour, const char *text)
{
    int len = (int)strlen(text);
    int left = (UI_WIDTH - len) / 2;
    int right = UI_WIDTH - len - left;

    if (left < 0) left = 0;
    if (right < 0) right = 0;
    if (ui_enabled)
        printf("%s%*s%s%*s%s%s\n", barColour, left, "", text, right, "", UI_RESET, UI_THEME);
    else
        printf("%*s%s\n", left, "", text);
}

static void ui_blankBar(const char *barColour)
{
    ui_bar(barColour, "");
}

/* Clears the screen and repaints it with the theme background. */
static void ui_clear(void)
{
    if (ui_enabled)
        printf("%s\033[2J\033[H", UI_THEME);
    else
        printf("\n\n");
}

/* Called once at start-up: turns on ANSI support on Windows and paints the theme. */
static void ui_init(int useColour)
{
    ui_enabled = useColour;
#ifdef _WIN32
    {
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode) ||
            !SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            ui_enabled = 0;     /* old console: fall back to plain text */
    }
#endif
    if (ui_enabled)
    {
        printf("%s\033[2J\033[H", UI_THEME);
        fflush(stdout);
    }
}

/* Restores the normal console colours (registered with atexit). */
static void ui_shutdown(void)
{
    if (ui_enabled)
    {
        printf("%s\n", UI_RESET);
        fflush(stdout);
    }
}

/* Title block used at the top of each sub menu. */
static void ui_menuTitle(const char *barColour, const char *title)
{
    printf("\n");
    ui_blankBar(barColour);
    ui_bar(barColour, title);
    ui_blankBar(barColour);
}

/* One coloured menu line: "  1. Text" with a coloured number. */
static void ui_item(const char *numberColour, const char *number, const char *text)
{
    if (ui_enabled)
        printf("  %s%s.%s %s\n", numberColour, number, UI_THEME, text);
    else
        printf("  %s. %s\n", number, text);
}

/* Application banner shown above the main menu. */
static void ui_banner(void)
{
    printf("\n");
    ui_blankBar(UI_BAR_MAIN);
    ui_bar(UI_BAR_MAIN, "ABC ELECTRONICS");
    ui_bar(UI_BAR_MAIN, "INVENTORY MANAGEMENT SYSTEM");
    ui_bar(UI_BAR_SUB, "C Programming + MySQL Database");
}

/* Coloured input prompt, e.g. "Enter your choice: ". */
static void ui_prompt(const char *text)
{
    if (ui_enabled) printf("%s%s%s", UI_GOLD, text, UI_THEME);
    else printf("%s", text);
}

static void ui_ok(const char *text)
{
    if (ui_enabled) printf("%s%s%s\n", UI_GREEN, text, UI_THEME);
    else printf("%s\n", text);
}

static void ui_error(const char *text)
{
    if (ui_enabled) printf("%s%s%s\n", UI_RED, text, UI_THEME);
    else printf("%s\n", text);
}

#endif /* UI_THEME_H */
