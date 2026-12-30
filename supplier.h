#ifndef SUPPLIER_H
#define SUPPLIER_H

/* Supplier Management for the existing inventory_db schema. */
#include "db_connection.h"
#include "ui_theme.h"

typedef struct
{
    int supplier_id;
    char supplier_name[101];
    char contact_person[101];
    char phone[21];
    char email[101];
    char address[256];
} Supplier;

/* Reads one line. Returns 1 on success; rejects overlong input. */
static inline int supplierInput(const char *prompt, char *buffer, size_t size)
{
    size_t len;
    int ch;

    if (buffer == NULL || size < 2)
        return 0;

    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL)
        return 0;

    len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n')
    {
        buffer[--len] = '\0';
    }
    else if (!feof(stdin))
    {
        ch = getchar();
        if (ch != '\n' && ch != EOF)
        {
            while (ch != '\n' && ch != EOF)
                ch = getchar();
            printf("Input is too long. Please try again.\n");
            return 0;
        }
    }

    if (len > 0 && buffer[len - 1] == '\r')
        buffer[len - 1] = '\0';

    return 1;
}

static inline int supplierCheckConnection(void)
{
    return dbCheckConnection();
}

static inline int supplierParsePositiveId(const char *input, int *id)
{
    char *end = NULL;
    long value;

    if (input == NULL || id == NULL || input[0] == '\0')
        return 0;

    value = strtol(input, &end, 10);
    if (end == input || *end != '\0' || value <= 0 || value > INT_MAX)
        return 0;

    *id = (int)value;
    return 1;
}

/* Prints the six columns returned by supplier SELECT statements. */
static inline int supplierPrintResult(MYSQL_STMT *stmt)
{
    MYSQL_BIND result[6];
    unsigned long lengths[6] = {0};
    my_bool is_null[6] = {0};
    my_bool errors[6] = {0};
    int id = 0;
    char name[101] = {0}, contact[101] = {0}, phone[21] = {0};
    char email[101] = {0}, address[256] = {0};
    int status, rows = 0;

    memset(result, 0, sizeof(result));
    result[0].buffer_type = MYSQL_TYPE_LONG;
    result[0].buffer = &id;

#define SUPPLIER_BIND_TEXT(i, field, arr) do { \
    result[i].buffer_type = MYSQL_TYPE_STRING; \
    result[i].buffer = arr; \
    result[i].buffer_length = (unsigned long)(sizeof(arr) - 1); \
    result[i].length = &lengths[i]; \
    result[i].is_null = &is_null[i]; \
    result[i].error = &errors[i]; \
} while (0)

    SUPPLIER_BIND_TEXT(1, supplier_name, name);
    SUPPLIER_BIND_TEXT(2, contact_person, contact);
    SUPPLIER_BIND_TEXT(3, phone, phone);
    SUPPLIER_BIND_TEXT(4, email, email);
    SUPPLIER_BIND_TEXT(5, address, address);
#undef SUPPLIER_BIND_TEXT

    if (mysql_stmt_bind_result(stmt, result) != 0)
    {
        printf("Unable to bind supplier results: %s\n", mysql_stmt_error(stmt));
        return -1;
    }

    printf("\n================ SUPPLIER DETAILS ================\n");
    while ((status = mysql_stmt_fetch(stmt)) == 0 || status == MYSQL_DATA_TRUNCATED)
    {
        if (!is_null[1]) name[lengths[1] < sizeof(name) ? lengths[1] : sizeof(name)-1] = '\0';
        if (!is_null[2]) contact[lengths[2] < sizeof(contact) ? lengths[2] : sizeof(contact)-1] = '\0';
        if (!is_null[3]) phone[lengths[3] < sizeof(phone) ? lengths[3] : sizeof(phone)-1] = '\0';
        if (!is_null[4]) email[lengths[4] < sizeof(email) ? lengths[4] : sizeof(email)-1] = '\0';
        if (!is_null[5]) address[lengths[5] < sizeof(address) ? lengths[5] : sizeof(address)-1] = '\0';

        printf("\nSupplier ID    : %d\n", id);
        printf("Supplier Name  : %s\n", is_null[1] ? "" : name);
        printf("Contact Person : %s\n", is_null[2] ? "" : contact);
        printf("Phone          : %s\n", is_null[3] ? "" : phone);
        printf("Email          : %s\n", is_null[4] ? "" : email);
        printf("Address        : %s\n", is_null[5] ? "" : address);
        printf("---------------------------------------------------\n");
        if (status == MYSQL_DATA_TRUNCATED)
            printf("Warning: one or more returned fields were truncated.\n");
        rows++;
    }

    if (status != MYSQL_NO_DATA)
    {
        printf("Error reading supplier results: %s\n", mysql_stmt_error(stmt));
        return -1;
    }
    return rows;
}

static inline int supplierBindString(MYSQL_BIND *bind, char *value)
{
    memset(bind, 0, sizeof(*bind));
    bind->buffer_type = MYSQL_TYPE_STRING;
    bind->buffer = value;
    bind->buffer_length = (unsigned long)strlen(value);
    return 1;
}

static inline int supplierBindId(MYSQL_BIND *bind, int *id)
{
    memset(bind, 0, sizeof(*bind));
    bind->buffer_type = MYSQL_TYPE_LONG;
    bind->buffer = id;
    return 1;
}

/* 1. Add supplier. MySQL generates supplier_id using AUTO_INCREMENT. */
static inline void addSupplier(void)
{
    Supplier s;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[5];
    const char *query = "INSERT INTO suppliers (supplier_name, contact_person, phone, email, address) VALUES (?, ?, ?, ?, ?)";

    if (!supplierCheckConnection()) return;
    memset(&s, 0, sizeof(s));
    printf("\n========== ADD SUPPLIER ==========\n");

    if (!supplierInput("Supplier name: ", s.supplier_name, sizeof(s.supplier_name)) ||
        !supplierInput("Contact person: ", s.contact_person, sizeof(s.contact_person)) ||
        !supplierInput("Phone: ", s.phone, sizeof(s.phone)) ||
        !supplierInput("Email: ", s.email, sizeof(s.email)) ||
        !supplierInput("Address: ", s.address, sizeof(s.address)))
    {
        printf("Input cancelled or too long. Supplier was not added.\n");
        return;
    }
    if (s.supplier_name[0] == '\0')
    {
        printf("Supplier name is required.\n");
        return;
    }

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) { printf("Could not initialize SQL statement.\n"); return; }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0)
    {
        printf("Prepare failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt); return;
    }

    supplierBindString(&param[0], s.supplier_name);
    supplierBindString(&param[1], s.contact_person);
    supplierBindString(&param[2], s.phone);
    supplierBindString(&param[3], s.email);
    supplierBindString(&param[4], s.address);

    if (mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0)
        printf("Could not add supplier: %s\n", mysql_stmt_error(stmt));
    else
        printf("Supplier added successfully. New Supplier ID: %lu\n", (unsigned long)mysql_stmt_insert_id(stmt));
    mysql_stmt_close(stmt);
}

/* 2. View all suppliers. */
static inline void viewSuppliers(void)
{
    MYSQL_STMT *stmt;
    const char *query = "SELECT supplier_id, supplier_name, contact_person, phone, email, address FROM suppliers ORDER BY supplier_id";
    int rows;

    if (!supplierCheckConnection()) return;
    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) { printf("Could not initialize SQL statement.\n"); return; }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_execute(stmt) != 0 || mysql_stmt_store_result(stmt) != 0)
    {
        printf("Could not retrieve suppliers: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt); return;
    }
    rows = supplierPrintResult(stmt);
    if (rows == 0) printf("No suppliers found.\n");
    mysql_stmt_free_result(stmt);
    mysql_stmt_close(stmt);
}

/* 3. Search by exact ID or partial supplier name. */
static inline void searchSupplier(void)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];
    char choice[10], search_name[101], pattern[103], id_text[32];
    int id, rows;
    const char *id_query = "SELECT supplier_id, supplier_name, contact_person, phone, email, address FROM suppliers WHERE supplier_id = ?";
    const char *name_query = "SELECT supplier_id, supplier_name, contact_person, phone, email, address FROM suppliers WHERE supplier_name LIKE ? ORDER BY supplier_name";
    const char *query;

    if (!supplierCheckConnection()) return;
    printf("\n========== SEARCH SUPPLIER ==========\n1. Search by ID\n2. Search by name\n");
    if (!supplierInput("Choice: ", choice, sizeof(choice))) return;

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) { printf("Could not initialize SQL statement.\n"); return; }
    memset(param, 0, sizeof(param));

    if (strcmp(choice, "1") == 0)
    {
        if (!supplierInput("Supplier ID: ", id_text, sizeof(id_text)) || !supplierParsePositiveId(id_text, &id))
        { printf("Please enter a valid positive Supplier ID.\n"); mysql_stmt_close(stmt); return; }
        query = id_query;
        supplierBindId(&param[0], &id);
    }
    else if (strcmp(choice, "2") == 0)
    {
        if (!supplierInput("Supplier name (or part of name): ", search_name, sizeof(search_name)) || search_name[0] == '\0')
        { printf("Please enter a valid supplier name.\n"); mysql_stmt_close(stmt); return; }
        snprintf(pattern, sizeof(pattern), "%%%s%%", search_name);
        query = name_query;
        supplierBindString(&param[0], pattern);
    }
    else
    { printf("Invalid search choice.\n"); mysql_stmt_close(stmt); return; }

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0 ||
        mysql_stmt_store_result(stmt) != 0)
    {
        printf("Search failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt); return;
    }
    rows = supplierPrintResult(stmt);
    if (rows == 0) printf("Supplier not found.\n");
    mysql_stmt_free_result(stmt);
    mysql_stmt_close(stmt);
}

/* Shared update helper: prepares, binds and executes an UPDATE statement. */
static inline void supplierExecuteUpdate(const char *query, MYSQL_BIND *param, int id)
{
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (stmt == NULL) { printf("Could not initialize SQL statement.\n"); return; }
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0)
    {
        printf("Update failed: %s\n", mysql_stmt_error(stmt));
    }
    else if (mysql_stmt_affected_rows(stmt) > 0)
    {
        printf("Supplier details updated successfully.\n");
    }
    else
    {
        printf("No row changed. Supplier ID may not exist, or the entered values are unchanged.\n");
    }
    mysql_stmt_close(stmt);
    (void)id;
}

/* 4. Update one selected field or all supplier fields. */
static inline void updateSupplier(void)
{
    MYSQL_BIND param[6];
    char id_text[32], choice[16];
    char name[101], contact[101], phone[21], email[101], address[256];
    int id;
    const char *query = NULL;
    int count = 0;

    if (!supplierCheckConnection()) return;
    printf("\n========== UPDATE SUPPLIER ==========\n");
    if (!supplierInput("Supplier ID to update: ", id_text, sizeof(id_text)) || !supplierParsePositiveId(id_text, &id))
    { printf("Please enter a valid positive Supplier ID.\n"); return; }

    printf("\n1. Supplier Name\n2. Contact Person\n3. Phone\n4. Email\n5. Address\n6. All Details\n");
    if (!supplierInput("Enter choice: ", choice, sizeof(choice))) return;
    memset(param, 0, sizeof(param));

    if (strcmp(choice, "1") == 0)
    {
        query = "UPDATE suppliers SET supplier_name = ? WHERE supplier_id = ?";
        if (!supplierInput("New supplier name: ", name, sizeof(name)) || name[0] == '\0')
        { printf("Supplier name is required; update cancelled.\n"); return; }
        supplierBindString(&param[0], name); supplierBindId(&param[1], &id); count = 2;
    }
    else if (strcmp(choice, "2") == 0)
    {
        query = "UPDATE suppliers SET contact_person = ? WHERE supplier_id = ?";
        if (!supplierInput("New contact person: ", contact, sizeof(contact))) { printf("Update cancelled.\n"); return; }
        supplierBindString(&param[0], contact); supplierBindId(&param[1], &id); count = 2;
    }
    else if (strcmp(choice, "3") == 0)
    {
        query = "UPDATE suppliers SET phone = ? WHERE supplier_id = ?";
        if (!supplierInput("New phone: ", phone, sizeof(phone))) { printf("Update cancelled.\n"); return; }
        supplierBindString(&param[0], phone); supplierBindId(&param[1], &id); count = 2;
    }
    else if (strcmp(choice, "4") == 0)
    {
        query = "UPDATE suppliers SET email = ? WHERE supplier_id = ?";
        if (!supplierInput("New email: ", email, sizeof(email))) { printf("Update cancelled.\n"); return; }
        supplierBindString(&param[0], email); supplierBindId(&param[1], &id); count = 2;
    }
    else if (strcmp(choice, "5") == 0)
    {
        query = "UPDATE suppliers SET address = ? WHERE supplier_id = ?";
        if (!supplierInput("New address: ", address, sizeof(address))) { printf("Update cancelled.\n"); return; }
        supplierBindString(&param[0], address); supplierBindId(&param[1], &id); count = 2;
    }
    else if (strcmp(choice, "6") == 0)
    {
        query = "UPDATE suppliers SET supplier_name = ?, contact_person = ?, phone = ?, email = ?, address = ? WHERE supplier_id = ?";
        if (!supplierInput("New supplier name: ", name, sizeof(name)) || name[0] == '\0' ||
            !supplierInput("New contact person: ", contact, sizeof(contact)) ||
            !supplierInput("New phone: ", phone, sizeof(phone)) ||
            !supplierInput("New email: ", email, sizeof(email)) ||
            !supplierInput("New address: ", address, sizeof(address)))
        { printf("Invalid input or input cancelled. Update not performed.\n"); return; }
        supplierBindString(&param[0], name); supplierBindString(&param[1], contact);
        supplierBindString(&param[2], phone); supplierBindString(&param[3], email);
        supplierBindString(&param[4], address); supplierBindId(&param[5], &id); count = 6;
    }
    else
    { printf("Invalid update choice.\n"); return; }

    (void)count;
    supplierExecuteUpdate(query, param, id);
}

/* Counts references safely; -1 indicates a query/binding/fetch error. */
static inline long long supplierCountReferences(const char *query, int id)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1], result[1];
    unsigned long long count = 0;
    int status;

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) return -1;
    memset(param, 0, sizeof(param));
    memset(result, 0, sizeof(result));
    supplierBindId(&param[0], &id);

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)) != 0 ||
        mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0 ||
        mysql_stmt_store_result(stmt) != 0)
    { mysql_stmt_close(stmt); return -1; }

    result[0].buffer_type = MYSQL_TYPE_LONGLONG;
    result[0].buffer = &count;
    result[0].is_unsigned = 1;
    if (mysql_stmt_bind_result(stmt, result) != 0)
    { mysql_stmt_close(stmt); return -1; }
    status = mysql_stmt_fetch(stmt);
    mysql_stmt_close(stmt);
    if (status != 0) return -1;
    if (count > LLONG_MAX) return LLONG_MAX;
    return (long long)count;
}

/* 5. Delete only if no products or purchases refer to this supplier. */
static inline void deleteSupplier(void)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];
    char id_text[32];
    int id;
    long long product_count, purchase_count;
    const char *product_query = "SELECT COUNT(*) FROM products WHERE supplier_id = ?";
    const char *purchase_query = "SELECT COUNT(*) FROM purchases WHERE supplier_id = ?";
    const char *delete_query = "DELETE FROM suppliers WHERE supplier_id = ?";

    if (!supplierCheckConnection()) return;
    printf("\n========== DELETE SUPPLIER ==========\n");
    if (!supplierInput("Supplier ID to delete: ", id_text, sizeof(id_text)) || !supplierParsePositiveId(id_text, &id))
    { printf("Please enter a valid positive Supplier ID.\n"); return; }

    product_count = supplierCountReferences(product_query, id);
    purchase_count = supplierCountReferences(purchase_query, id);
    if (product_count < 0 || purchase_count < 0)
    { printf("Could not check supplier references. No deletion was attempted.\n"); return; }
    if (product_count > 0 || purchase_count > 0)
    {
        printf("Supplier cannot be deleted because product or purchase records refer to it.\n");
        printf("Products linked: %lld\nPurchases linked: %lld\n", product_count, purchase_count);
        return;
    }

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL) { printf("Could not initialize SQL statement.\n"); return; }
    if (mysql_stmt_prepare(stmt, delete_query, (unsigned long)strlen(delete_query)) != 0)
    { printf("Prepare failed: %s\n", mysql_stmt_error(stmt)); mysql_stmt_close(stmt); return; }
    memset(param, 0, sizeof(param));
    supplierBindId(&param[0], &id);

    if (mysql_stmt_bind_param(stmt, param) != 0 || mysql_stmt_execute(stmt) != 0)
        printf("Delete failed: %s\n", mysql_stmt_error(stmt));
    else if (mysql_stmt_affected_rows(stmt) > 0)
        printf("Supplier deleted successfully.\n");
    else
        printf("Supplier ID not found.\n");
    mysql_stmt_close(stmt);
}

/* Supplier submenu; called from the main menu. */
static inline void supplierMenu(void)
{
    char choice[10];
    for (;;)
    {
        ui_menuTitle(UI_BAR_SUP, "SUPPLIER MANAGEMENT");
        ui_item(UI_GOLD, "1", "Add Supplier");
        ui_item(UI_GOLD, "2", "View All Suppliers");
        ui_item(UI_GOLD, "3", "Search Supplier");
        ui_item(UI_GOLD, "4", "Update Supplier");
        ui_item(UI_GOLD, "5", "Delete Supplier");
        ui_item(UI_GOLD, "6", "Back to Main Menu");
        if (!supplierInput("Enter your choice: ", choice, sizeof(choice)))
        { printf("Input ended. Returning to main menu.\n"); return; }

        if (strcmp(choice, "1") == 0) addSupplier();
        else if (strcmp(choice, "2") == 0) viewSuppliers();
        else if (strcmp(choice, "3") == 0) searchSupplier();
        else if (strcmp(choice, "4") == 0) updateSupplier();
        else if (strcmp(choice, "5") == 0) deleteSupplier();
        else if (strcmp(choice, "6") == 0) { printf("Returning to Main Menu...\n"); return; }
        else ui_error("Invalid choice. Please select 1 to 6.");
    }
}

#endif /* SUPPLIER_H */
