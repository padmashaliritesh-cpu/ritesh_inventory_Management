#ifndef STOCK_MANAGEMENT_H
#define STOCK_MANAGEMENT_H

/*
 * Module 5: Stock Management
 * Uses the shared connection "conn" from db_connection.h
 */

#include "db_connection.h"
#include "ui_theme.h"

#define SM_STOCK_LINE "========================================================="
#define SM_STOCK_DASH "-------------------------------------------------------"

static void sm_stock_title(const char *title) {
    printf("\n%s\n%*s%s\n%s\n\n", SM_STOCK_LINE,
           (int)(57 - strlen(title)) / 2, "", title, SM_STOCK_LINE);
}

static MYSQL_RES *sm_stock_query(const char *query) {
    MYSQL_RES *result;

    if (conn == NULL) {
        printf("Database is not connected.\n");
        return NULL;
    }
    if (mysql_query(conn, query) || (result = mysql_store_result(conn)) == NULL) {
        printf("Database error: %s\n", mysql_error(conn));
        return NULL;
    }
    return result;
}

/* Prints a table of: id, name, stock, reorder level */
static void sm_stock_report(const char *title, const char *totalLabel, const char *query) {
    MYSQL_RES *result = sm_stock_query(query);
    MYSQL_ROW row;

    if (result == NULL) return;

    sm_stock_title(title);
    printf("%-14s%-18s%-9s%s\n%s\n", "PRODUCT ID", "PRODUCT NAME",
           "STOCK", "REORDER LEVEL", SM_STOCK_DASH);
    while ((row = mysql_fetch_row(result)) != NULL)
        printf("%-14s%-17.17s %-9s%s\n", row[0], row[1], row[2],
               row[3] ? row[3] : "-");
    printf("\n%s: %llu\n", totalLabel,
           (unsigned long long)mysql_num_rows(result));
    mysql_free_result(result);
}

void sm_viewStock(void) {
    sm_stock_report("CURRENT STOCK REPORT", "Total Products",
        "SELECT product_id,product_name,quantity,reorder_level "
        "FROM products ORDER BY product_id");
}

void sm_lowStockReport(void) {
    sm_stock_report("LOW STOCK REPORT", "Total Low Stock Products",
        "SELECT product_id,product_name,quantity,reorder_level FROM products "
        "WHERE quantity > 0 AND quantity <= reorder_level ORDER BY product_id");
}

void sm_outOfStockReport(void) {
    sm_stock_report("OUT OF STOCK REPORT", "Total Out of Stock Products",
        "SELECT product_id,product_name,quantity,reorder_level FROM products "
        "WHERE quantity = 0 ORDER BY product_id");
}

void sm_inventoryValue(void) {
    MYSQL_RES *result = sm_stock_query(
        "SELECT product_id,product_name,quantity,purchase_price,"
        "quantity * purchase_price FROM products ORDER BY product_id");
    MYSQL_ROW row;
    double total = 0;

    if (result == NULL) return;

    sm_stock_title("INVENTORY VALUATION REPORT");
    printf("%-12s%-18s%-7s%-10s%s\n%s\n", "PRODUCT ID", "PRODUCT NAME",
           "STOCK", "PRICE", "VALUE", SM_STOCK_DASH);
    while ((row = mysql_fetch_row(result)) != NULL) {
        printf("%-12s%-17.17s %-7s%-10s%s\n", row[0], row[1], row[2], row[3], row[4]);
        total += atof(row[4]);
    }
    printf("\nTotal Inventory Value: %.2f\n", total);
    mysql_free_result(result);
}


/* Stock movement history: every purchase adds stock (+), every sale removes it (-).
   Built from purchase_items and sale_items, so no extra table is needed. */
void sm_stockMovementHistory(void) {
    MYSQL_RES *result = sm_stock_query(
        "SELECT m.move_date, m.move_type, m.product_id, p.product_name, m.change_qty, m.ref "
        "FROM ("
        " SELECT pu.purchase_date AS move_date, 'PURCHASE (IN)' AS move_type, pi.product_id,"
        "  pi.quantity AS change_qty, CONCAT('Purchase #', pu.purchase_id) AS ref,"
        "  pu.purchase_id AS ref_id, pi.purchase_item_id AS item_id"
        " FROM purchase_items pi JOIN purchases pu ON pu.purchase_id = pi.purchase_id"
        " UNION ALL"
        " SELECT s.sale_date, 'SALE (OUT)', si.product_id, -si.quantity,"
        "  CONCAT('Sale #', s.sale_id), s.sale_id, si.sale_item_id"
        " FROM sale_items si JOIN sales s ON s.sale_id = si.sale_id"
        ") m JOIN products p ON p.product_id = m.product_id "
        "ORDER BY m.move_date, m.move_type, m.ref_id, m.item_id");
    MYSQL_ROW row;

    if (result == NULL) return;

    sm_stock_title("STOCK MOVEMENT HISTORY");
    printf("%-12s%-16s%-12s%-18s%-9s%s\n%s\n", "DATE", "TYPE", "PRODUCT ID",
           "PRODUCT NAME", "CHANGE", "REFERENCE", SM_STOCK_DASH);
    while ((row = mysql_fetch_row(result)) != NULL) {
        long change = atol(row[4]);
        char signedQty[24];
        snprintf(signedQty, sizeof(signedQty), "%+ld", change);
        printf("%-12s%-16s%-12s%-17.17s %-9s%s\n", row[0], row[1], row[2], row[3],
               signedQty, row[5]);
    }
    printf("\nTotal Movements: %llu\n", (unsigned long long)mysql_num_rows(result));
    mysql_free_result(result);
}

void sm_stockMenu(void) {
    char line[100];
    int choice;

    do {
        ui_menuTitle(UI_BAR_STK, "STOCK MANAGEMENT");
        ui_item(UI_GOLD, "1", "View Stock");
        ui_item(UI_GOLD, "2", "Low Stock Report");
        ui_item(UI_GOLD, "3", "Out of Stock Products");
        ui_item(UI_GOLD, "4", "Inventory Value");
        ui_item(UI_GOLD, "5", "Stock Movement History");
        ui_item(UI_GOLD, "6", "Back to Main Menu");
        printf("Enter your choice: ");

        if (fgets(line, sizeof(line), stdin) == NULL) return;
        if (sscanf(line, "%d", &choice) != 1) choice = 0;

        switch (choice) {
            case 1: sm_viewStock(); break;
            case 2: sm_lowStockReport(); break;
            case 3: sm_outOfStockReport(); break;
            case 4: sm_inventoryValue(); break;
            case 5: sm_stockMovementHistory(); break;
            case 6: break;
            default: ui_error("Invalid choice.");
        }
        if (choice != 6) {
            printf("\nPress Enter to continue...");
            if (fgets(line, sizeof(line), stdin) == NULL) return;
        }
    } while (choice != 6);
}

/* Called from the main menu. */
void openStockModule(void) {
    if (!dbCheckConnection()) return;
    sm_stockMenu();
}

#endif

