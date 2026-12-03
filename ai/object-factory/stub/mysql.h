#ifndef MYSQL_H_STUB
#define MYSQL_H_STUB
/* minimal MySQL C API stub: complete types, for syntax-checking only.
   Field chain matches legacy libmysqlclient (result->data->data->data). */
#ifdef __cplusplus
extern "C" {
#endif
typedef struct st_mysql { int _dummy; } MYSQL;
typedef struct st_mysql_field { char *name; } MYSQL_FIELD;
typedef char **MYSQL_ROW;
typedef unsigned long long my_ulonglong;

typedef struct st_mysql_field_data { char **data; } MYSQL_FIELD_DATA;
typedef struct st_mysql_data { MYSQL_FIELD_DATA *data; } MYSQL_DATA;
typedef struct st_mysql_res { MYSQL_DATA *data; } MYSQL_RES;

MYSQL *mysql_init(MYSQL *mysql);
MYSQL *mysql_real_connect(MYSQL *mysql, const char *host, const char *user, const char *passwd,
                          const char *db, unsigned int port, const char *unix_socket, unsigned long clientflag);
void mysql_close(MYSQL *mysql);
int mysql_query(MYSQL *mysql, const char *q);
MYSQL_RES *mysql_store_result(MYSQL *mysql);
void mysql_free_result(MYSQL_RES *result);
my_ulonglong mysql_num_rows(MYSQL_RES *result);
unsigned int mysql_num_fields(MYSQL_RES *result);
MYSQL_FIELD *mysql_fetch_fields(MYSQL_RES *result);
MYSQL_ROW mysql_fetch_row(MYSQL_RES *result);
unsigned long *mysql_fetch_lengths(MYSQL_RES *result);
int mysql_next_result(MYSQL *mysql);
const char *mysql_error(MYSQL *mysql);
unsigned int mysql_errno(MYSQL *mysql);
unsigned long mysql_affected_rows(MYSQL *mysql);
#ifdef __cplusplus
}
#endif
#endif
