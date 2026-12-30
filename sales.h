#ifndef SALES_H
#define SALES_H

#include "db_connection.h"
#include "ui_theme.h"

/* Function to accept integer input */
static int getSalesInput(const char *message)
{
    char input[100];
    char *end;
    long value;

    printf("%s", message);

    if (fgets(input, sizeof(input), stdin) == NULL)
        return -1;

    value = strtol(input, &end, 10);

    while (*end == ' ' || *end == '\t')
        end++;

    if (end == input || (*end != '\n' && *end != '\0'))
    {
        printf("Invalid input! Enter a number.\n");
        return -1;
    }

    if (value < 0 || value > 2147483647L)
    {
        printf("Invalid number!\n");
        return -1;
    }

    return (int)value;
}

/* 1. Check Stock Availability */
static void checkStockAvailability(MYSQL *conn)
{
    int product_id;
    char query[300];

    MYSQL_RES *result;
    MYSQL_ROW row;

    printf("\n===== CHECK STOCK AVAILABILITY =====\n");

    product_id = getSalesInput("Enter Product ID: ");

    if (product_id <= 0)
    {
        printf("Invalid Product ID!\n");
        return;
    }

    snprintf(query, sizeof(query),
             "SELECT product_name, quantity "
             "FROM products WHERE product_id = %d",
             product_id);

    if (mysql_query(conn, query))
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
    {
        printf("Result Error: %s\n", mysql_error(conn));
        return;
    }

    row = mysql_fetch_row(result);

    if (row == NULL)
    {
        printf("Product not found!\n");
    }
    else
    {
        int stock = atoi(row[1]);

        printf("\nProduct Name: %s\n", row[0]);
        printf("Available Stock: %d\n", stock);

        if (stock > 0)
            printf("Status: Stock Available\n");
        else
            printf("Status: Out of Stock\n");
    }

    mysql_free_result(result);
}

/* 2. Calculate Total Bill */
static void calculateTotalBill(MYSQL *conn)
{
    int product_id, quantity, stock;
    double price, total;

    char query[300];

    MYSQL_RES *result;
    MYSQL_ROW row;

    printf("\n===== CALCULATE TOTAL BILL =====\n");

    product_id = getSalesInput("Enter Product ID: ");

    if (product_id <= 0)
    {
        printf("Invalid Product ID!\n");
        return;
    }

    quantity = getSalesInput("Enter Quantity: ");

    if (quantity <= 0)
    {
        printf("Invalid Quantity!\n");
        return;
    }

    snprintf(query, sizeof(query),
             "SELECT product_name, selling_price, quantity "
             "FROM products WHERE product_id = %d",
             product_id);

    if (mysql_query(conn, query))
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
    {
        printf("Result Error: %s\n", mysql_error(conn));
        return;
    }

    row = mysql_fetch_row(result);

    if (row == NULL)
    {
        printf("Product not found!\n");
        mysql_free_result(result);
        return;
    }

    price = atof(row[1]);
    stock = atoi(row[2]);

    printf("\nProduct Name: %s\n", row[0]);
    printf("Selling Price: Rs. %.2f\n", price);
    printf("Available Stock: %d\n", stock);

    if (quantity > stock)
    {
        printf("Insufficient Stock!\n");
    }
    else
    {
        total = price * quantity;

        printf("Quantity: %d\n", quantity);
        printf("Total Bill: Rs. %.2f\n", total);
    }

    mysql_free_result(result);
}

/* 3. Record Product Sale */
static void recordSale(MYSQL *conn)
{
    int product_id, quantity, stock;
    int sale_id;

    double price, total;

    char product_name[101];
    char query[1000];

    MYSQL_RES *result;
    MYSQL_ROW row;

    printf("\n===== RECORD PRODUCT SALE =====\n");

    product_id = getSalesInput("Enter Product ID: ");

    if (product_id <= 0)
    {
        printf("Invalid Product ID!\n");
        return;
    }

    quantity = getSalesInput("Enter Quantity: ");

    if (quantity <= 0)
    {
        printf("Invalid Quantity!\n");
        return;
    }

    /* Start transaction */
    if (mysql_query(conn, "START TRANSACTION"))
    {
        printf("Transaction Error: %s\n", mysql_error(conn));
        return;
    }

    /* Fetch product details and lock the row */
    snprintf(query, sizeof(query),
             "SELECT product_name, selling_price, quantity "
             "FROM products WHERE product_id = %d FOR UPDATE",
             product_id);

    if (mysql_query(conn, query))
    {
        printf("Database Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
    {
        printf("Result Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    row = mysql_fetch_row(result);

    if (row == NULL)
    {
        printf("Product not found!\n");
        mysql_free_result(result);
        goto rollback;
    }

    strncpy(product_name, row[0], sizeof(product_name) - 1);
    product_name[sizeof(product_name) - 1] = '\0';

    price = atof(row[1]);
    stock = atoi(row[2]);

    mysql_free_result(result);

    /* Check available stock */
    if (quantity > stock)
    {
        printf("Insufficient Stock!\n");
        printf("Available Stock: %d\n", stock);
        goto rollback;
    }

    /* Calculate bill */
    total = price * quantity;

    /* Insert sale record */
    snprintf(query, sizeof(query),
             "INSERT INTO sales (sale_date, total_amount) "
             "VALUES (CURDATE(), %.2f)",
             total);

    if (mysql_query(conn, query))
    {
        printf("Sales Insert Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    sale_id = (int)mysql_insert_id(conn);

    /* Insert sale item details */
    snprintf(query, sizeof(query),
             "INSERT INTO sale_items "
             "(sale_id, product_id, quantity, unit_price, subtotal) "
             "VALUES (%d, %d, %d, %.2f, %.2f)",
             sale_id, product_id, quantity, price, total);

    if (mysql_query(conn, query))
    {
        printf("Sale Details Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    /* Automatically decrease stock */
    snprintf(query, sizeof(query),
             "UPDATE products "
             "SET quantity = quantity - %d "
             "WHERE product_id = %d AND quantity >= %d",
             quantity, product_id, quantity);

    if (mysql_query(conn, query))
    {
        printf("Stock Update Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    if (mysql_affected_rows(conn) != 1)
    {
        printf("Stock update failed!\n");
        goto rollback;
    }

    /* Save all changes */
    if (mysql_query(conn, "COMMIT"))
    {
        printf("Commit Error: %s\n", mysql_error(conn));
        goto rollback;
    }

    printf("\n===== SALE RECORDED SUCCESSFULLY =====\n");
    printf("Sale ID: %d\n", sale_id);
    printf("Product Name: %s\n", product_name);
    printf("Selling Price: Rs. %.2f\n", price);
    printf("Quantity: %d\n", quantity);
    printf("Total Bill: Rs. %.2f\n", total);
    printf("Remaining Stock: %d\n", stock - quantity);

    return;

rollback:
    mysql_query(conn, "ROLLBACK");
    printf("\nSale cancelled. Changes rolled back.\n");
}

/* 4. View Sales History */
static void viewSalesHistory(MYSQL *conn)
{
    MYSQL_RES *result;
    MYSQL_ROW row;

    const char *query =
        "SELECT s.sale_id, s.sale_date, p.product_name, "
        "si.quantity, si.unit_price, si.subtotal "
        "FROM sales s "
        "INNER JOIN sale_items si ON s.sale_id = si.sale_id "
        "INNER JOIN products p ON si.product_id = p.product_id "
        "ORDER BY s.sale_id DESC";

    printf("\n===== SALES HISTORY =====\n");

    if (mysql_query(conn, query))
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
    {
        printf("Result Error: %s\n", mysql_error(conn));
        return;
    }

    if (mysql_num_rows(result) == 0)
    {
        printf("No Sales Records Found!\n");
        mysql_free_result(result);
        return;
    }

    printf("\n");
    printf("%-10s %-12s %-20s %-10s %-12s %-12s\n",
           "Sale ID", "Date", "Product",
           "Quantity", "Unit Price", "Subtotal");

    printf("--------------------------------------------------------------------------\n");

    while ((row = mysql_fetch_row(result)) != NULL)
    {
        printf("%-10s %-12s %-20s %-10s %-12s %-12s\n",
               row[0], row[1], row[2],
               row[3], row[4], row[5]);
    }

    mysql_free_result(result);
}

/* Sales Management Main Menu */
static void salesMenu(MYSQL *conn)
{
    int choice;

    do
    {
        ui_menuTitle(UI_BAR_SAL, "SALES MANAGEMENT");
        ui_item(UI_RED, "1", "Record Product Sale");
        ui_item(UI_RED, "2", "Check Stock Availability");
        ui_item(UI_RED, "3", "Calculate Total Bill");
        ui_item(UI_RED, "4", "View Sales History");
        ui_item(UI_RED, "0", "Back to Main Menu");

        choice = getSalesInput("Enter your choice: ");

        switch (choice)
        {
            case 1:
                recordSale(conn);
                break;

            case 2:
                checkStockAvailability(conn);
                break;

            case 3:
                calculateTotalBill(conn);
                break;

            case 4:
                viewSalesHistory(conn);
                break;

            case 0:
                printf("Returning to Main Menu...\n");
                break;

            default:
                ui_error("Invalid choice! Please try again.");
        }

    } while (choice != 0);
}

#endif