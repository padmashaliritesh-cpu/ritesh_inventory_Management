#ifndef PRODUCTS_H
#define PRODUCTS_H

/*
 * Module 1: Product Management
 * Uses the shared connection "conn" from db_connection.h
 */

#include "db_connection.h"
#include "ui_theme.h"

typedef struct
{
    int product_id;
    char product_name[100];
    char category[50];
    float purchase_price;
    float selling_price;
    int quantity;
    int reorder_level;
    int supplier_id;
} Product;

static inline int pm_checkConnection(void)
{
    return dbCheckConnection();
}

static inline void pm_closeDB(void)
{
    dbDisconnect();
}

/* ---------- Common helper functions ---------- */

static inline void pm_pauseScreen(void)
{
    printf("\nPress Enter to continue...");
    getchar();
}

/* Reads one line of text. Asks again if the line is too long. */
static inline void pm_readText(const char *prompt, char *buffer, size_t size)
{
    int ch;

    while (1)
    {
        printf("%s", prompt);
        if (fgets(buffer, (int)size, stdin) == NULL)
        {
            printf("\nInput closed. Exiting...\n");
            pm_closeDB();
            exit(1);
        }

        if (strchr(buffer, '\n') != NULL)
        {
            buffer[strcspn(buffer, "\n")] = '\0';
            return;
        }

        /* no newline, so the line did not fit in the buffer */
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
        printf("Input is too long. Please try again.\n");
    }
}

/* Reads a whole number that is not smaller than minimum. */
static inline int pm_readInt(const char *prompt, int minimum)
{
    char line[32];
    char *end;
    long value;

    while (1)
    {
        pm_readText(prompt, line, sizeof(line));
        value = strtol(line, &end, 10);
        if (end != line && *end == '\0' && value >= minimum && value <= INT_MAX)
            return (int)value;
        printf("Invalid input. Please enter a whole number (%d or more).\n", minimum);
    }
}

/* Reads a price. It cannot be negative. */
static inline float pm_readFloat(const char *prompt)
{
    char line[32];
    char *end;
    double value;

    while (1)
    {
        pm_readText(prompt, line, sizeof(line));
        value = strtod(line, &end);
        if (end != line && *end == '\0' && value >= 0 && value <= 99999999.0)
            return (float)value;
        printf("Invalid input. Please enter a non-negative number.\n");
    }
}

static inline void pm_showError(MYSQL_STMT *stmt)
{
    unsigned int code = mysql_stmt_errno(stmt);

    if (code == 1452)
        printf("Supplier ID does not exist. Add the supplier first.\n");
    else if (code == 1451)
        printf("Cannot delete: this product has purchase/sales history.\n");
    else
        printf("Database error: %s\n", mysql_stmt_error(stmt));
}

static inline void pm_bindString(MYSQL_BIND *bind, char *value)
{
    memset(bind, 0, sizeof(*bind));
    bind->buffer_type = MYSQL_TYPE_STRING;
    bind->buffer = value;
    bind->buffer_length = (unsigned long)strlen(value);
}

static inline void pm_bindInt(MYSQL_BIND *bind, int *value)
{
    memset(bind, 0, sizeof(*bind));
    bind->buffer_type = MYSQL_TYPE_LONG;
    bind->buffer = value;
}

static inline void pm_bindFloat(MYSQL_BIND *bind, float *value)
{
    memset(bind, 0, sizeof(*bind));
    bind->buffer_type = MYSQL_TYPE_FLOAT;
    bind->buffer = value;
}

/* Prints the rows of a product SELECT as a table. Returns the number of rows.
   Columns must be: product_id, product_name, category, purchase_price,
   selling_price, quantity, reorder_level, supplier_id */
static inline int pm_showProducts(MYSQL_STMT *stmt)
{
    MYSQL_BIND result[8];
    char value[8][101];
    int i, status, rows = 0;

    memset(value, 0, sizeof(value));
    memset(result, 0, sizeof(result));
    for (i = 0; i < 8; i++)
    {
        result[i].buffer_type = MYSQL_TYPE_STRING;
        result[i].buffer = value[i];
        result[i].buffer_length = 100;
    }

    if (mysql_stmt_bind_result(stmt, result) != 0)
    {
        printf("Unable to read result: %s\n", mysql_stmt_error(stmt));
        return -1;
    }

    while ((status = mysql_stmt_fetch(stmt)) == 0 || status == MYSQL_DATA_TRUNCATED)
    {
        if (rows == 0)
        {
            printf("\n%-6s %-26s %-16s %-12s %-12s %-6s %-8s %s\n", "ID", "PRODUCT NAME",
                   "CATEGORY", "PURCHASE", "SELLING", "QTY", "REORDER", "SUPPLIER");
            printf("-----------------------------------------------------------------------------------------------------\n");
        }
        printf("%-6s %-26.25s %-16.15s %-12s %-12s %-6s %-8s %s\n", value[0], value[1],
               value[2], value[3], value[4], value[5], value[6], value[7]);
        rows++;
        memset(value, 0, sizeof(value));
    }

    if (status != MYSQL_NO_DATA)
    {
        printf("Error reading result: %s\n", mysql_stmt_error(stmt));
        return -1;
    }
    return rows;
}

/* Returns 1 if the product exists, 0 if not, -1 on database error. */
static inline int pm_productExists(int product_id)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];
    const char *query = "SELECT product_id FROM products WHERE product_id = ?";
    int found = -1;

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) return -1;

    pm_bindInt(&param[0], &product_id);
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) == 0 &&
        mysql_stmt_bind_param(stmt, param) == 0 &&
        mysql_stmt_execute(stmt) == 0 &&
        mysql_stmt_store_result(stmt) == 0)
    {
        found = (mysql_stmt_num_rows(stmt) > 0) ? 1 : 0;
    }
    else
        printf("Database error: %s\n", mysql_stmt_error(stmt));

    mysql_stmt_close(stmt);
    return found;
}

/* ---------- Module 1: Product Management ---------- */

static inline void addProduct(void)
{
    Product p;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[7];
    const char *query = "INSERT INTO products (product_name, category, purchase_price, selling_price, quantity, reorder_level, supplier_id) VALUES (?, ?, ?, ?, ?, ?, ?)";

    if (!pm_checkConnection()) return;
    memset(&p, 0, sizeof(p));

    pm_readText("Product name: ", p.product_name, sizeof(p.product_name));
    if (strlen(p.product_name) == 0)
    {
        printf("Product name is required.\n");
        return;
    }
    pm_readText("Category: ", p.category, sizeof(p.category));
    p.purchase_price = pm_readFloat("Purchase price: ");
    p.selling_price = pm_readFloat("Selling price: ");
    p.quantity = pm_readInt("Opening quantity: ", 0);
    p.reorder_level = pm_readInt("Reorder level: ", 0);
    p.supplier_id = pm_readInt("Supplier ID: ", 1);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Could not initialize SQL statement.\n");
        return;
    }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0)
    {
        printf("Prepare failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    pm_bindString(&param[0], p.product_name);
    pm_bindString(&param[1], p.category);
    pm_bindFloat(&param[2], &p.purchase_price);
    pm_bindFloat(&param[3], &p.selling_price);
    pm_bindInt(&param[4], &p.quantity);
    pm_bindInt(&param[5], &p.reorder_level);
    pm_bindInt(&param[6], &p.supplier_id);

    if (mysql_stmt_bind_param(stmt, param) != 0)
        printf("Binding failed: %s\n", mysql_stmt_error(stmt));
    else if (mysql_stmt_execute(stmt) != 0)
        pm_showError(stmt);
    else
        printf("Product added successfully. Product ID: %lu\n",
               (unsigned long)mysql_stmt_insert_id(stmt));

    mysql_stmt_close(stmt);
}

static inline void viewProducts(void)
{
    MYSQL_STMT *stmt;
    const char *query = "SELECT product_id, product_name, category, purchase_price, selling_price, quantity, reorder_level, supplier_id FROM products ORDER BY product_id";
    int rows;

    if (!pm_checkConnection()) return;
    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Could not initialize SQL statement.\n");
        return;
    }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_execute(stmt) != 0 ||
        mysql_stmt_store_result(stmt) != 0)
    {
        printf("Could not retrieve products: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    rows = pm_showProducts(stmt);
    if (rows == 0)
        printf("No products found.\n");
    else if (rows > 0)
        printf("\nTotal Products: %d\n", rows);

    mysql_stmt_free_result(stmt);
    mysql_stmt_close(stmt);
}

static inline void searchProduct(void)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];
    int choice, product_id, rows;
    char product_name[100], pattern[102];
    const char *query;
    const char *idQuery = "SELECT product_id, product_name, category, purchase_price, selling_price, quantity, reorder_level, supplier_id FROM products WHERE product_id = ?";
    const char *nameQuery = "SELECT product_id, product_name, category, purchase_price, selling_price, quantity, reorder_level, supplier_id FROM products WHERE product_name LIKE ? ORDER BY product_id";

    if (!pm_checkConnection()) return;
    choice = pm_readInt("Search by: 1. Product ID  2. Product Name : ", 0);

    memset(param, 0, sizeof(param));
    if (choice == 1)
    {
        product_id = pm_readInt("Enter product ID: ", 1);
        query = idQuery;
        pm_bindInt(&param[0], &product_id);
    }
    else if (choice == 2)
    {
        pm_readText("Enter product name: ", product_name, sizeof(product_name));
        if (strlen(product_name) == 0)
        {
            printf("Please enter a product name.\n");
            return;
        }
        snprintf(pattern, sizeof(pattern), "%%%s%%", product_name);
        query = nameQuery;
        pm_bindString(&param[0], pattern);
    }
    else
    {
        printf("Invalid choice.\n");
        return;
    }

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Could not initialize SQL statement.\n");
        return;
    }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_bind_param(stmt, param) != 0 ||
        mysql_stmt_execute(stmt) != 0 ||
        mysql_stmt_store_result(stmt) != 0)
    {
        printf("Search failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    rows = pm_showProducts(stmt);
    if (rows == 0) printf("Product not found.\n");

    mysql_stmt_free_result(stmt);
    mysql_stmt_close(stmt);
}

/* Runs one UPDATE statement that is already prepared as text + bound values. */
static inline void pm_executeUpdate(const char *query, MYSQL_BIND *param)
{
    MYSQL_STMT *stmt = mysql_stmt_init(conn);

    if (stmt == NULL)
    {
        printf("Could not initialize SQL statement.\n");
        return;
    }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_bind_param(stmt, param) != 0)
        printf("Database error: %s\n", mysql_stmt_error(stmt));
    else if (mysql_stmt_execute(stmt) != 0)
        pm_showError(stmt);
    else if (mysql_stmt_affected_rows(stmt) > 0)
        printf("Product updated successfully.\n");
    else
        printf("No change made. The new value is the same as the old one.\n");

    mysql_stmt_close(stmt);
}

static inline void updateProduct(void)
{
    MYSQL_BIND param[2];
    int product_id, choice, reorder_level, supplier_id;
    float purchase_price, selling_price;
    char product_name[100], category[50];
    const char *query;

    if (!pm_checkConnection()) return;
    product_id = pm_readInt("Enter product ID to update: ", 1);
    if (pm_productExists(product_id) != 1)
    {
        printf("Product not found.\n");
        return;
    }

    printf("1. Update name\n2. Update category\n3. Update purchase price\n");
    printf("4. Update selling price\n5. Update reorder level\n6. Update supplier ID\n");
    choice = pm_readInt("Choice: ", 0);

    memset(param, 0, sizeof(param));
    switch (choice)
    {
        case 1:
            pm_readText("New product name: ", product_name, sizeof(product_name));
            if (strlen(product_name) == 0)
            {
                printf("Product name is required.\n");
                return;
            }
            query = "UPDATE products SET product_name = ? WHERE product_id = ?";
            pm_bindString(&param[0], product_name);
            break;
        case 2:
            pm_readText("New category: ", category, sizeof(category));
            query = "UPDATE products SET category = ? WHERE product_id = ?";
            pm_bindString(&param[0], category);
            break;
        case 3:
            purchase_price = pm_readFloat("New purchase price: ");
            query = "UPDATE products SET purchase_price = ? WHERE product_id = ?";
            pm_bindFloat(&param[0], &purchase_price);
            break;
        case 4:
            selling_price = pm_readFloat("New selling price: ");
            query = "UPDATE products SET selling_price = ? WHERE product_id = ?";
            pm_bindFloat(&param[0], &selling_price);
            break;
        case 5:
            reorder_level = pm_readInt("New reorder level: ", 0);
            query = "UPDATE products SET reorder_level = ? WHERE product_id = ?";
            pm_bindInt(&param[0], &reorder_level);
            break;
        case 6:
            supplier_id = pm_readInt("New supplier ID: ", 1);
            query = "UPDATE products SET supplier_id = ? WHERE product_id = ?";
            pm_bindInt(&param[0], &supplier_id);
            break;
        default:
            printf("Invalid choice.\n");
            return;
    }
    pm_bindInt(&param[1], &product_id);

    pm_executeUpdate(query, param);
}

static inline void deleteProduct(void)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];
    int product_id;
    const char *query = "DELETE FROM products WHERE product_id = ?";

    if (!pm_checkConnection()) return;
    product_id = pm_readInt("Enter product ID to delete: ", 1);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Could not initialize SQL statement.\n");
        return;
    }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0)
    {
        printf("Prepare failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    pm_bindInt(&param[0], &product_id);

    if (mysql_stmt_bind_param(stmt, param) != 0)
        printf("Binding failed: %s\n", mysql_stmt_error(stmt));
    else if (mysql_stmt_execute(stmt) != 0)
        pm_showError(stmt);
    else if (mysql_stmt_affected_rows(stmt) > 0)
        printf("Product deleted.\n");
    else
        printf("Product ID not found.\n");

    mysql_stmt_close(stmt);
}

static inline void productMenu(void)
{
    int choice;

    do
    {
        ui_menuTitle(UI_BAR_PRD, "PRODUCT MANAGEMENT");
        ui_item(UI_GREEN, "1", "Add Product");
        ui_item(UI_GREEN, "2", "View All Products");
        ui_item(UI_GREEN, "3", "Search Product");
        ui_item(UI_GREEN, "4", "Update Product");
        ui_item(UI_GREEN, "5", "Delete Product");
        ui_item(UI_GREEN, "6", "Back to Main Menu");
        choice = pm_readInt("Enter choice: ", 0);

        switch (choice)
        {
            case 1: addProduct(); break;
            case 2: viewProducts(); break;
            case 3: searchProduct(); break;
            case 4: updateProduct(); break;
            case 5: deleteProduct(); break;
            case 6: break;
            default: ui_error("Invalid choice.");
        }
        if (choice != 6) pm_pauseScreen();
    } while (choice != 6);
}

/* Called from the main menu. */
static inline void openProductModule(void)
{
    if (!dbCheckConnection()) return;
    productMenu();
}

#endif
