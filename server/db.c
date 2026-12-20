#include <stdio.h>
#include <sqlite3.h>

#include "db.h"

#define DB_PATH "traffic.db"

static sqlite3 *db;

static const char *create_tables_sql =
    "CREATE TABLE IF NOT EXISTS streets("
    "  name TEXT PRIMARY KEY NOT NULL,"
    "  speed_limit INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS incidents("
    "  type TEXT NOT NULL,"
    "  street TEXT NOT NULL,"
    "  number INTEGER NOT NULL,"
    "  user TEXT NOT NULL,"
    "  reported_at INTEGER NOT NULL);"
    "CREATE TABLE IF NOT EXISTS news("
    "  id INTEGER PRIMARY KEY,"
    "  category TEXT NOT NULL,"
    "  text TEXT NOT NULL);";

static bool run_sql(const char *sql)
{
  char *error_message = NULL;

  if (sqlite3_exec(db, sql, NULL, NULL, &error_message) != SQLITE_OK)
  {
    fprintf(stderr, "[server] SQL error: %s\n", error_message);
    sqlite3_free(error_message);
    return false;
  }

  return true;
}

bool db_open(void)
{
  if (sqlite3_open(DB_PATH, &db) != SQLITE_OK)
  {
    fprintf(stderr, "[server] Cannot open the database: %s\n", sqlite3_errmsg(db));
    sqlite3_close(db);
    return false;
  }

  return run_sql(create_tables_sql);
}

