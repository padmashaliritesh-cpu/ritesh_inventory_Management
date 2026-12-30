
#ifndef DB_CONNECTION_H
#define DB_CONNECTION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <stdbool.h>

#if defined(__has_include)
    #if __has_include(<mysql.h>)
        #include <mysql.h>
    #elif __has_include(<mysql/mysql.h>)
        #include <mysql/mysql.h>
    #else
        #error "mysql.h not found. Check MySQL include path."
    #endif
#else
    #include <mysql.h>
#endif

/* Shared connection: defined only once in main.c */
extern MYSQL *conn;

#define DB_CONFIG_FILE "db.cfg"
#define DB_CONFIG_ALT "DBConfig.txt"

typedef struct
{
    char host[128];
    char user[64];
    char password[128];
    char database[64];
    unsigned int port;
} DBSettings;

/* Remove leading and trailing spaces */
static char *dbTrim(char *text)
{
    char *end;

    while (*text && isspace((unsigned char)*text))
        text++;

    end = text + strlen(text);

    while (end > text && isspace((unsigned char)end[-1]))
        *--end = '\0';

    return text;
}

/* Read database configuration */
static int dbLoadSettings(DBSettings *cfg)
{
    FILE *fp;
    char line[512];

    memset(cfg, 0, sizeof(*cfg));

    strcpy(cfg->host, "localhost");
    strcpy(cfg->user, "root");
    strcpy(cfg->database, "inventory_db");

    cfg->port = 3306;

    fp = fopen(DB_CONFIG_FILE, "r");

    if (fp == NULL)
        fp = fopen(DB_CONFIG_ALT, "r");

    if (fp == NULL)
    {
        printf("Database configuration file not found!\n");
        return 0;
    }

    while (fgets(line, sizeof(line), fp))
    {
        char *key = dbTrim(line);
        char *value;
        char *equals;
        size_t len;

        if (*key == '\0' || *key == '#' || *key == ';')
            continue;

        equals = strchr(key, '=');

        if (equals == NULL)
            continue;

        *equals = '\0';

        key = dbTrim(key);
        value = dbTrim(equals + 1);

        len = strlen(value);

        if (len >= 2 &&
            ((value[0] == '"' && value[len - 1] == '"') ||
             (value[0] == '\'' && value[len - 1] == '\'')))
        {
            value[len - 1] = '\0';
            value++;
        }

        if (strcmp(key, "host") == 0)
            snprintf(cfg->host, sizeof(cfg->host), "%s", value);

        else if (strcmp(key, "user") == 0)
            snprintf(cfg->user, sizeof(cfg->user), "%s", value);

        else if (strcmp(key, "password") == 0)
            snprintf(cfg->password, sizeof(cfg->password), "%s", value);

        else if (strcmp(key, "database") == 0 ||
                 strcmp(key, "db_name") == 0)
            snprintf(cfg->database, sizeof(cfg->database), "%s", value);

        else if (strcmp(key, "port") == 0)
        {
            unsigned long port = strtoul(value, NULL, 10);

            if (port > 0 && port <= 65535)
                cfg->port = (unsigned int)port;
        }
    }

    fclose(fp);

    return 1;
}

/* Create required database tables */
static int dbEnsureTables(void)
{
    const char *queries[] =
    {
        "CREATE TABLE IF NOT EXISTS suppliers ("
        "supplier_id INT AUTO_INCREMENT PRIMARY KEY,"
        "supplier_name VARCHAR(100) NOT NULL,"
        "contact_person VARCHAR(100), phone VARCHAR(20),"
        "email VARCHAR(100), address VARCHAR(255))",

        "CREATE TABLE IF NOT EXISTS products ("
        "product_id INT AUTO_INCREMENT PRIMARY KEY,"
        "product_name VARCHAR(100) NOT NULL,"
        "category VARCHAR(50),"
        "purchase_price DECIMAL(10,2) NOT NULL,"
        "selling_price DECIMAL(10,2) NOT NULL,"
        "quantity INT NOT NULL DEFAULT 0,"
        "reorder_level INT DEFAULT 10,"
        "supplier_id INT,"
        "FOREIGN KEY (supplier_id) REFERENCES suppliers(supplier_id),"
        "CHECK (purchase_price >= 0),"
        "CHECK (selling_price >= 0),"
        "CHECK (quantity >= 0))",

        "CREATE TABLE IF NOT EXISTS purchases ("
        "purchase_id INT AUTO_INCREMENT PRIMARY KEY,"
        "supplier_id INT NOT NULL,"
        "purchase_date DATE NOT NULL,"
        "total_amount DECIMAL(12,2),"
        "FOREIGN KEY (supplier_id) REFERENCES suppliers(supplier_id))",

        "CREATE TABLE IF NOT EXISTS purchase_items ("
        "purchase_item_id INT AUTO_INCREMENT PRIMARY KEY,"
        "purchase_id INT NOT NULL,"
        "product_id INT NOT NULL,"
        "quantity INT NOT NULL,"
        "unit_price DECIMAL(10,2) NOT NULL,"
        "subtotal DECIMAL(12,2),"
        "FOREIGN KEY (purchase_id) REFERENCES purchases(purchase_id),"
        "FOREIGN KEY (product_id) REFERENCES products(product_id),"
        "CHECK (quantity > 0))",

        "CREATE TABLE IF NOT EXISTS sales ("
        "sale_id INT AUTO_INCREMENT PRIMARY KEY,"
        "sale_date DATE NOT NULL,"
        "total_amount DECIMAL(12,2))",

        "CREATE TABLE IF NOT EXISTS sale_items ("
        "sale_item_id INT AUTO_INCREMENT PRIMARY KEY,"
        "sale_id INT NOT NULL,"
        "product_id INT NOT NULL,"
        "quantity INT NOT NULL,"
        "unit_price DECIMAL(10,2),"
        "subtotal DECIMAL(12,2),"
        "FOREIGN KEY (sale_id) REFERENCES sales(sale_id),"
        "FOREIGN KEY (product_id) REFERENCES products(product_id),"
        "CHECK (quantity > 0))"
    };

    size_t i;

    for (i = 0; i < sizeof(queries) / sizeof(queries[0]); i++)
    {
        if (mysql_query(conn, queries[i]))
        {
            printf("Table creation error: %s\n", mysql_error(conn));
            return 0;
        }
    }

    return 1;
}

/* Connect to MySQL */
static int dbConnect(void)
{
    DBSettings cfg;
    char query[256];

    if (!dbLoadSettings(&cfg))
        return 0;

    conn = mysql_init(NULL);

    if (conn == NULL)
    {
        printf("MySQL initialization failed!\n");
        return 0;
    }

    if (mysql_real_connect(
            conn,
            cfg.host,
            cfg.user,
            cfg.password,
            NULL,
            cfg.port,
            NULL,
            0) == NULL)
    {
        printf("Connection failed: %s\n", mysql_error(conn));
        mysql_close(conn);
        conn = NULL;
        return 0;
    }

    if (strchr(cfg.database, '`') != NULL)
    {
        printf("Invalid database name!\n");
        mysql_close(conn);
        conn = NULL;
        return 0;
    }

    snprintf(query, sizeof(query),
             "CREATE DATABASE IF NOT EXISTS `%s`", cfg.database);

    if (mysql_query(conn, query) != 0 ||
        mysql_select_db(conn, cfg.database) != 0 ||
        !dbEnsureTables())
    {
        printf("Database error: %s\n", mysql_error(conn));

        mysql_close(conn);
        conn = NULL;

        return 0;
    }

    mysql_set_character_set(conn, "utf8mb4");

    printf("Database connected successfully!\n");

    return 1;
}

/* Disconnect database */
static void dbDisconnect(void)
{
    if (conn != NULL)
    {
        mysql_close(conn);
        conn = NULL;
    }
}

/* Check database connection */
static int dbCheckConnection(void)
{
    if (conn == NULL || mysql_ping(conn) != 0)
    {
        printf("Database is not connected!\n");
        return 0;
    }

    return 1;
}

#endif
