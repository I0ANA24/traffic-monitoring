#include <stdio.h>
#include <time.h>
#include <sqlite3.h>

#include "db.h"

#define DB_PATH "traffic.db"
#define SCHEMA_SQL_PATH "sql/schema.sql"
#define SEED_SQL_PATH "sql/seed.sql"
#define MAX_SQL_FILE_SIZE 16384

static sqlite3 *db;

static void print_sql_error(void)
{
  fprintf(stderr, "[server] SQL error: %s\n", sqlite3_errmsg(db));
}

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

static bool run_sql_file(const char *path)
{
  char sql_text[MAX_SQL_FILE_SIZE + 1];
  FILE *file;
  size_t bytes_read;

  file = fopen(path, "r");
  if (file == NULL)
  {
    fprintf(stderr, "[server] Cannot open %s\n", path);
    return false;
  }

  bytes_read = fread(sql_text, 1, MAX_SQL_FILE_SIZE, file);
  fclose(file);

  if (bytes_read == MAX_SQL_FILE_SIZE)
  {
    fprintf(stderr, "[server] %s is larger than %d bytes\n", path, MAX_SQL_FILE_SIZE);
    return false;
  }

  sql_text[bytes_read] = '\0';
  return run_sql(sql_text);
}

bool db_open(void)
{
  if (sqlite3_open(DB_PATH, &db) != SQLITE_OK)
  {
    fprintf(stderr, "[server] Cannot open the database: %s\n", sqlite3_errmsg(db));
    sqlite3_close(db);
    return false;
  }

  return run_sql_file(SCHEMA_SQL_PATH) && run_sql_file(SEED_SQL_PATH);
}

bool db_street_exists(const char *street)
{
  return db_get_normal_limit(street) != UNKNOWN_SPEED_LIMIT;
}

int db_get_normal_limit(const char *street)
{
  sqlite3_stmt *statement;
  int normal_limit = UNKNOWN_SPEED_LIMIT;

  if (sqlite3_prepare_v2(db, "SELECT speed_limit FROM streets WHERE name = ?", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return UNKNOWN_SPEED_LIMIT;
  }

  sqlite3_bind_text(statement, 1, street, -1, SQLITE_STATIC);
  if (sqlite3_step(statement) == SQLITE_ROW)
    normal_limit = sqlite3_column_int(statement, 0);
  sqlite3_finalize(statement);

  return normal_limit;
}

void db_add_incident(const char *type, const char *street, int number, const char *user)
{
  sqlite3_stmt *statement;

  if (sqlite3_prepare_v2(db, "INSERT INTO incidents (type, street, number, user, reported_at) VALUES (?, ?, ?, ?, ?)", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return;
  }

  sqlite3_bind_text(statement, 1, type, -1, SQLITE_STATIC);
  sqlite3_bind_text(statement, 2, street, -1, SQLITE_STATIC);
  sqlite3_bind_int(statement, 3, number);
  sqlite3_bind_text(statement, 4, user, -1, SQLITE_STATIC);
  sqlite3_bind_int64(statement, 5, time(NULL));

  if (sqlite3_step(statement) != SQLITE_DONE)
    print_sql_error();

  sqlite3_finalize(statement);
}

static bool has_active_incident_at_moment(const char *street, time_t moment)
{
  sqlite3_stmt *statement;
  bool has_active_incident = false;

  if (sqlite3_prepare_v2(db, "SELECT 1 FROM incidents WHERE street = ? AND reported_at >= ?", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return false;
  }

  sqlite3_bind_text(statement, 1, street, -1, SQLITE_STATIC);
  sqlite3_bind_int64(statement, 2, moment - INCIDENT_DURATION_SECONDS);

  if (sqlite3_step(statement) == SQLITE_ROW)
    has_active_incident = true;

  sqlite3_finalize(statement);

  return has_active_incident;
}

bool db_has_active_incident(const char *street)
{
  return has_active_incident_at_moment(street, time(NULL));
}

bool db_has_incident_expired_between(const char *street, time_t last_check_time, time_t now)
{
  return has_active_incident_at_moment(street, last_check_time) && !has_active_incident_at_moment(street, now);
}

int db_get_active_incidents(struct incident incidents[], int max_count)
{
  sqlite3_stmt *statement;
  int count = 0;

  if (sqlite3_prepare_v2(db, "SELECT type, street, number, user FROM incidents WHERE reported_at >= ? ORDER BY reported_at LIMIT ?", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return 0;
  }

  sqlite3_bind_int64(statement, 1, time(NULL) - INCIDENT_DURATION_SECONDS);
  sqlite3_bind_int(statement, 2, max_count);

  while (count < max_count && sqlite3_step(statement) == SQLITE_ROW)
  {
    snprintf(incidents[count].type, sizeof(incidents[count].type), "%s", (const char *)sqlite3_column_text(statement, 0));
    snprintf(incidents[count].street, sizeof(incidents[count].street), "%s", (const char *)sqlite3_column_text(statement, 1));
    incidents[count].number = sqlite3_column_int(statement, 2);
    snprintf(incidents[count].user, sizeof(incidents[count].user), "%s", (const char *)sqlite3_column_text(statement, 3));
    count++;
  }

  sqlite3_finalize(statement);

  return count;
}

int db_count_news(const char *category)
{
  sqlite3_stmt *statement;
  int news_count = 0;

  if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM news WHERE category = ?", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return 0;
  }

  sqlite3_bind_text(statement, 1, category, -1, SQLITE_STATIC);
  if (sqlite3_step(statement) == SQLITE_ROW)
    news_count = sqlite3_column_int(statement, 0);
  sqlite3_finalize(statement);

  return news_count;
}

bool db_get_news_text(const char *category, int news_position, char *text, size_t text_size)
{
  sqlite3_stmt *statement;
  bool found = false;

  if (sqlite3_prepare_v2(db, "SELECT text FROM news WHERE category = ? ORDER BY id LIMIT 1 OFFSET ?", -1, &statement, NULL) != SQLITE_OK)
  {
    print_sql_error();
    return false;
  }

  sqlite3_bind_text(statement, 1, category, -1, SQLITE_STATIC);
  sqlite3_bind_int(statement, 2, news_position);

  if (sqlite3_step(statement) == SQLITE_ROW)
  {
    snprintf(text, text_size, "%s", (const char *)sqlite3_column_text(statement, 0));
    found = true;
  }

  sqlite3_finalize(statement);

  return found;
}
