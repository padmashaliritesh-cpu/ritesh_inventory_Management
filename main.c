/*
 * ABC ELECTRONICS - INVENTORY MANAGEMENT SYSTEM
 * C Programming + MySQL Database
 *
 * Integrated application: one main menu that opens every module.
 *
 *   1. Product Management    (products.h)
 *   2. Supplier Management   (supplier.h)
 *   3. Purchase Management   (purchase_management.h)
 *   4. Sales Management      (sales.h)
 *   5. Stock Management      (stock.h)
 *   6. Reports and Analytics (reports.h)
 *   7. Exit Application
 *
 * All modules share the single MySQL connection opened in db_connection.h.
 * Each header is included in this one file only.
 *
 * Build (Linux):
 *   gcc main.c -o inventory $(mysql_config --cflags --libs)
 * Build (Windows, MySQL 8.0 default path):
 *   gcc main.c -o inventory.exe -I"C:/Program Files/MySQL/MySQL Server 8.0/include" -L"C:/Program Files/MySQL/MySQL Server 8.0/lib" -lmysql
 *   (copy libmysql.dll next to inventory.exe)
 */

#include "db_connection.h"
#include "ui_theme.h"

#include "products.h"
#include "supplier.h"
#include "purchase_management.h"
#include "sales.h"
#include "stock.h"
#include "reports.h"


MYSQL *conn = NULL;

/* Reads the main-menu choice. Returns -1 for invalid input, -2 when input has ended. */
static int readMainChoice(void)
{
    char line[64];
    char *end;
    long value;

    ui_prompt("Enter your choice: ");
    fflush(stdout);

    if (fgets(line, sizeof(line), stdin) == NULL)
        return -2;

    if (strchr(line, '\n') == NULL)
    {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
        return -1;
    }

    value = strtol(line, &end, 10);
    while (*end == ' ' || *end == '\t')
        end++;
    if (end == line || (*end != '\n' && *end != '\r' && *end != '\0'))
        return -1;

    return (int)value;
}

static void showMainMenu(void)
{
    ui_banner();
    printf("\n");
    ui_bar(UI_BAR_SUB, "MAIN MENU");
    printf("\n");
    ui_item(UI_GREEN, "1", "Product Management");
    ui_item(UI_GOLD,  "2", "Supplier Management");
    ui_item(UI_CYAN,  "3", "Purchase Management");
    ui_item(UI_RED,   "4", "Sales Management");
    ui_item(UI_GOLD,  "5", "Stock Management");
    ui_item(UI_PINK,  "6", "Reports and Analytics");
    ui_item(UI_RED,   "7", "Exit Application");
    printf("\n");
}

int main(int argc, char *argv[])
{
    int choice;
    int redraw = 0;       /* clear the screen after coming back from a module */
    int useColour = 1;
    int i;

    for (i = 1; i < argc; i++)
        if (strcmp(argv[i], "--no-color") == 0 || strcmp(argv[i], "--no-colour") == 0)
            useColour = 0;
    if (getenv("NO_COLOR") != NULL)
        useColour = 0;

    ui_init(useColour);
    atexit(ui_shutdown);

    /* Flowchart 7.1: Initialize -> Connect to MySQL -> success? */
    ui_banner();
    printf("\nConnecting to MySQL...\n");
    if (!dbConnect())
    {
        ui_error("\nDatabase connection failed! Check db.cfg and that MySQL is running.");
        return 1;
    }
    ui_ok("Database connected successfully!");

    do
    {
        if (redraw)
            ui_clear();
        redraw = 0;

        showMainMenu(); 
        choice = readMainChoice();

        switch (choice)
        {
            case 1: openProductModule();   redraw = 1; break;
            case 2: supplierMenu();        redraw = 1; break;
            case 3: purchaseMenu();        redraw = 1; break;
            case 4: salesMenu(conn);       redraw = 1; break;
            case 5: openStockModule();     redraw = 1; break;
            case 6: reportsMenu(conn);     redraw = 1; break;
            case 7: break;
            case -2: choice = 7; break;      /* input closed: exit cleanly */
            default: ui_error("Invalid choice! Please enter a number from 1 to 7.");
        }
    } while (choice != 7);

    dbDisconnect();
    printf("\n");
    ui_bar(UI_BAR_MAIN, "Thank you for using ABC Electronics IMS!");
    return 0;
}
