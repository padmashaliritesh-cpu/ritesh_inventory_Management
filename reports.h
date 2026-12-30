#ifndef REPORTS_H
#define REPORTS_H

/*
 * Module 6: Reports and Analytics
 *
 * All reports are read-only (SELECT only) and use the shared inventory_db tables.
 *
 * Called from the main menu with the shared connection:
 *     reportsMenu(conn);
 */

#include "db_connection.h"
#include "ui_theme.h"

#define RP_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* One column of a report table */
typedef struct
{
    const char *heading;
    int width;
    int rightAlign;          /* 1 for numbers */
} RP_Column;

/* ---------- Common helpers ---------- */

static void rp_line(char ch, int length)
{
    while (length-- > 0)
        putchar(ch);
    putchar('\n');
}

static void rp_title(const char *title, int width)
{
    int pad = (width - (int)strlen(title)) / 2;

    printf("\n");
    rp_line('=', width);
    printf("%*s%s\n", pad > 0 ? pad : 0, "", title);
    rp_line('=', width);
}

/* Runs a SELECT. Returns NULL (after printing the reason) if it fails. */
static MYSQL_RES *rp_query(MYSQL *db, const char *sql)
{
    MYSQL_RES *result;

    if (db == NULL || mysql_ping(db) != 0)
    {
        printf("\nDatabase is not connected. Report cannot be generated.\n");
        return NULL;
    }
    if (mysql_query(db, sql) || (result = mysql_store_result(db)) == NULL)
    {
        printf("\nDatabase error: %s\n", mysql_error(db));
        return NULL;
    }
    return result;
}

static int rp_tableWidth(const RP_Column *cols, int count)
{
    int i, width = 0;

    for (i = 0; i < count; i++)
        width += cols[i].width + 1;
    return width - 1;
}

static void rp_cell(const RP_Column *col, const char *text)
{
    if (col->rightAlign)
        printf("%*s ", col->width, text);      /* never cut numbers */
    else
        printf("%-*.*s ", col->width, col->width, text);
}

/* Prints a titled table. Returns the number of rows, or -1 on error. */
static long rp_table(MYSQL *db, const char *title, const char *sql,
                     const RP_Column *cols, int count)
{
    MYSQL_RES *result = rp_query(db, sql);
    MYSQL_ROW row;
    long rows;
    int i, width = rp_tableWidth(cols, count);

    if (result == NULL)
        return -1;

    if ((int)mysql_num_fields(result) != count)
    {
        printf("\nReport columns do not match the query.\n");
        mysql_free_result(result);
        return -1;
    }

    rp_title(title, width);
    for (i = 0; i < count; i++)
        rp_cell(&cols[i], cols[i].heading);
    printf("\n");
    rp_line('-', width);

    rows = (long)mysql_num_rows(result);
    while ((row = mysql_fetch_row(result)) != NULL)
    {
        for (i = 0; i < count; i++)
            rp_cell(&cols[i], row[i] ? row[i] : "-");
        printf("\n");
    }
    if (rows == 0)
        printf("(no records found)\n");
    rp_line('-', width);

    mysql_free_result(result);
    return rows;
}

/* Prints one summary value, for example a total amount. */
static void rp_summary(MYSQL *db, const char *label, const char *sql)
{
    MYSQL_RES *result = rp_query(db, sql);
    MYSQL_ROW row;

    if (result == NULL)
        return;

    row = mysql_fetch_row(result);
    printf("%-28s: %s\n", label, (row && row[0]) ? row[0] : "0");
    mysql_free_result(result);
}

/* Lists bills whose stored amounts do not agree with quantity x unit price. */
static void rp_checkAmounts(MYSQL *db, const char *sql, const char *idHeading)
{
    const RP_Column cols[] = {
        {idHeading, 8, 0}, {"STORED TOTAL", 14, 1},
        {"SUM OF SUBTOTALS", 16, 1}, {"QTY x PRICE", 14, 1}
    };
    MYSQL_RES *result = rp_query(db, sql);
    unsigned long long rows;

    if (result == NULL)
        return;
    rows = mysql_num_rows(result);
    mysql_free_result(result);

    if (rows == 0)
    {
        printf("%-28s: %s\n", "Amount Check", "OK");
        return;
    }
    rp_table(db, "WARNING: AMOUNTS DO NOT MATCH", sql, cols, RP_COUNT(cols));
}

/* ---------- 1. Product list report ---------- */

static void productReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"ID", 5, 0}, {"PRODUCT NAME", 24, 0}, {"CATEGORY", 15, 0},
        {"PURCHASE", 11, 1}, {"SELLING", 11, 1}, {"STOCK", 7, 1},
        {"SUPPLIER", 22, 0}
    };

    long rows = rp_table(db, "PRODUCT LIST REPORT",
        "SELECT p.product_id, p.product_name, p.category, p.purchase_price, "
        "p.selling_price, p.quantity, s.supplier_name "
        "FROM products p LEFT JOIN suppliers s ON p.supplier_id = s.supplier_id "
        "ORDER BY p.product_id", cols, RP_COUNT(cols));

    if (rows < 0)
        return;

    printf("%-28s: %ld\n", "Total Products", rows);
    rp_summary(db, "Total Units in Stock",
               "SELECT COALESCE(SUM(quantity), 0) FROM products");
}

/* ---------- 2. Supplier report ---------- */

static void supplierReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"ID", 5, 0}, {"SUPPLIER NAME", 22, 0}, {"CONTACT", 16, 0},
        {"PHONE", 15, 0}, {"EMAIL", 26, 0}, {"PRODUCTS", 8, 1},
        {"PURCHASES", 9, 1}, {"PURCHASE VALUE", 15, 1}
    };

    long rows = rp_table(db, "SUPPLIER REPORT",
        "SELECT s.supplier_id, s.supplier_name, s.contact_person, s.phone, s.email, "
        "(SELECT COUNT(*) FROM products p WHERE p.supplier_id = s.supplier_id), "
        "(SELECT COUNT(*) FROM purchases pu WHERE pu.supplier_id = s.supplier_id), "
        "(SELECT COALESCE(SUM(pu.total_amount), 0) FROM purchases pu "
        " WHERE pu.supplier_id = s.supplier_id) "
        "FROM suppliers s ORDER BY s.supplier_id", cols, RP_COUNT(cols));

    if (rows >= 0)
        printf("%-28s: %ld\n", "Total Suppliers", rows);
}

/* ---------- 3. Purchase report ---------- */

static void purchaseReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"PUR.ID", 6, 0}, {"DATE", 10, 0}, {"SUPPLIER", 22, 0},
        {"PRODUCT", 24, 0}, {"QTY", 7, 1}, {"UNIT PRICE", 11, 1},
        {"SUBTOTAL", 14, 1}
    };

    if (rp_table(db, "PURCHASE REPORT",
        "SELECT pu.purchase_id, pu.purchase_date, s.supplier_name, p.product_name, "
        "pi.quantity, pi.unit_price, pi.subtotal "
        "FROM purchases pu "
        "JOIN suppliers s ON pu.supplier_id = s.supplier_id "
        "JOIN purchase_items pi ON pu.purchase_id = pi.purchase_id "
        "JOIN products p ON pi.product_id = p.product_id "
        "ORDER BY pu.purchase_id, pi.purchase_item_id", cols, RP_COUNT(cols)) < 0)
        return;

    rp_summary(db, "Total Purchase Transactions", "SELECT COUNT(*) FROM purchases");
    rp_summary(db, "Total Units Purchased",
               "SELECT COALESCE(SUM(quantity), 0) FROM purchase_items");
    rp_summary(db, "Total Purchase Amount",
               "SELECT COALESCE(SUM(total_amount), 0) FROM purchases");
    rp_checkAmounts(db,
        "SELECT h.purchase_id, h.total_amount, SUM(i.subtotal), "
        "SUM(i.quantity * i.unit_price) "
        "FROM purchases h LEFT JOIN purchase_items i ON h.purchase_id = i.purchase_id "
        "GROUP BY h.purchase_id, h.total_amount "
        "HAVING NOT (h.total_amount <=> SUM(i.quantity * i.unit_price)) "
        "OR SUM(NOT (i.subtotal <=> i.quantity * i.unit_price)) > 0 "
        "ORDER BY h.purchase_id", "PUR.ID");
}

/* ---------- 4. Sales report ---------- */

static void salesReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"SALE ID", 7, 0}, {"DATE", 10, 0}, {"PRODUCT", 24, 0},
        {"QTY", 7, 1}, {"UNIT PRICE", 11, 1}, {"SUBTOTAL", 14, 1}
    };
    static const RP_Column best[] = {
        {"PRODUCT", 24, 0}, {"UNITS SOLD", 10, 1}, {"REVENUE", 14, 1}
    };

    if (rp_table(db, "SALES REPORT",
        "SELECT s.sale_id, s.sale_date, p.product_name, "
        "si.quantity, si.unit_price, si.subtotal "
        "FROM sales s "
        "JOIN sale_items si ON s.sale_id = si.sale_id "
        "JOIN products p ON si.product_id = p.product_id "
        "ORDER BY s.sale_id, si.sale_item_id", cols, RP_COUNT(cols)) < 0)
        return;

    rp_summary(db, "Total Sales Transactions", "SELECT COUNT(*) FROM sales");
    rp_summary(db, "Total Units Sold",
               "SELECT COALESCE(SUM(quantity), 0) FROM sale_items");
    rp_summary(db, "Total Sales Amount",
               "SELECT COALESCE(SUM(total_amount), 0) FROM sales");
    rp_checkAmounts(db,
        "SELECT h.sale_id, h.total_amount, SUM(i.subtotal), "
        "SUM(i.quantity * i.unit_price) "
        "FROM sales h LEFT JOIN sale_items i ON h.sale_id = i.sale_id "
        "GROUP BY h.sale_id, h.total_amount "
        "HAVING NOT (h.total_amount <=> SUM(i.quantity * i.unit_price)) "
        "OR SUM(NOT (i.subtotal <=> i.quantity * i.unit_price)) > 0 "
        "ORDER BY h.sale_id", "SALE ID");

    rp_table(db, "TOP 5 SELLING PRODUCTS",
        "SELECT p.product_name, SUM(si.quantity) AS units, SUM(si.subtotal) "
        "FROM sale_items si JOIN products p ON si.product_id = p.product_id "
        "GROUP BY p.product_id, p.product_name "
        "ORDER BY units DESC, p.product_id LIMIT 5", best, RP_COUNT(best));
}

/* ---------- 5. Low-stock report ---------- */

static void lowStockReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"ID", 5, 0}, {"PRODUCT NAME", 24, 0}, {"STOCK", 7, 1},
        {"REORDER LEVEL", 13, 1}, {"STATUS", 12, 0}, {"SUPPLIER", 22, 0}
    };

    long rows = rp_table(db, "LOW STOCK REPORT",
        "SELECT p.product_id, p.product_name, p.quantity, "
        "COALESCE(p.reorder_level, 10), "
        "IF(p.quantity = 0, 'OUT OF STOCK', 'LOW'), s.supplier_name "
        "FROM products p LEFT JOIN suppliers s ON p.supplier_id = s.supplier_id "
        "WHERE p.quantity <= COALESCE(p.reorder_level, 10) "
        "ORDER BY p.quantity, p.product_id", cols, RP_COUNT(cols));

    if (rows >= 0)
        printf("%-28s: %ld\n", "Total Low Stock Products", rows);
}

/* ---------- 6. Inventory valuation report ---------- */

static void inventoryValuationReport(MYSQL *db)
{
    static const RP_Column cols[] = {
        {"ID", 5, 0}, {"PRODUCT NAME", 24, 0}, {"STOCK", 7, 1},
        {"PURCHASE PRICE", 14, 1}, {"VALUE", 16, 1}
    };
    static const RP_Column category[] = {
        {"CATEGORY", 24, 0}, {"UNITS", 10, 1}, {"VALUE", 16, 1}
    };

    /* Inventory value = SUM(quantity x purchase price) */
    if (rp_table(db, "INVENTORY VALUATION REPORT",
        "SELECT product_id, product_name, quantity, purchase_price, "
        "quantity * purchase_price "
        "FROM products ORDER BY product_id", cols, RP_COUNT(cols)) < 0)
        return;

    rp_summary(db, "Total Inventory Value",
               "SELECT COALESCE(SUM(quantity * purchase_price), 0) FROM products");

    rp_table(db, "VALUE BY CATEGORY",
        "SELECT COALESCE(NULLIF(category, ''), 'Uncategorised') AS cat, "
        "SUM(quantity), SUM(quantity * purchase_price) "
        "FROM products GROUP BY cat ORDER BY cat", category, RP_COUNT(category));
}

/* ---------- Reports menu ---------- */

/* Reads one line. Returns 0 when input has ended. */
static int rp_readLine(const char *prompt, char *buffer, size_t size)
{
    int ch;

    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buffer, (int)size, stdin) == NULL)
        return 0;

    if (strchr(buffer, '\n') == NULL)
    {
        while ((ch = getchar()) != '\n' && ch != EOF)
            buffer[0] = '\0';           /* too long: treat as invalid */
    }
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

static void reportsMenu(MYSQL *db)
{
    char choice[16], pause[16];

    for (;;)
    {
        ui_menuTitle(UI_BAR_REP, "REPORTS AND ANALYTICS");
        ui_item(UI_PINK, "1", "Product List Report");
        ui_item(UI_PINK, "2", "Supplier Report");
        ui_item(UI_PINK, "3", "Purchase Report");
        ui_item(UI_PINK, "4", "Sales Report");
        ui_item(UI_PINK, "5", "Low Stock Report");
        ui_item(UI_PINK, "6", "Inventory Valuation Report");
        ui_item(UI_PINK, "7", "Back to Main Menu");

        if (!rp_readLine("Enter your choice: ", choice, sizeof(choice)))
            return;

        if (strcmp(choice, "1") == 0)      productReport(db);
        else if (strcmp(choice, "2") == 0) supplierReport(db);
        else if (strcmp(choice, "3") == 0) purchaseReport(db);
        else if (strcmp(choice, "4") == 0) salesReport(db);
        else if (strcmp(choice, "5") == 0) lowStockReport(db);
        else if (strcmp(choice, "6") == 0) inventoryValuationReport(db);
        else if (strcmp(choice, "7") == 0) return;
        else
        {
            ui_error("Invalid choice. Please enter 1 to 7.");
            continue;
        }

        if (!rp_readLine("\nPress Enter to continue...", pause, sizeof(pause)))
            return;
    }
}

#endif /* REPORTS_H */
