/* SPDX-License-Identifier: Apache-2.0 */
#include <sqlite3.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <ctype.h>
#include <string.h>

static sqlite3 *db(uint64_t h){return (sqlite3*)(uintptr_t)h;}
static sqlite3_stmt *stmt(uint64_t h){return (sqlite3_stmt*)(uintptr_t)h;}
/* Handles are opaque and must be exclusively owned; use 0 only as invalid.
 * All return values are SQLite codes except sqlite3_column accessors. */
int32_t nq_sqlite_open(const char *path, void *out, int32_t timeout_ms) {
    if(!path||!out||timeout_ms<0) return SQLITE_MISUSE;
    *(uint64_t*)out=0; sqlite3 *conn=NULL;
    int rc=sqlite3_open_v2(path,&conn,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,NULL);
    if(rc!=SQLITE_OK){if(conn)sqlite3_close(conn);return rc;}
    sqlite3_extended_result_codes(conn,1);
    rc=sqlite3_busy_timeout(conn,timeout_ms);
    if(rc==SQLITE_OK) rc=sqlite3_exec(conn,"PRAGMA foreign_keys=ON; PRAGMA trusted_schema=OFF; PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;",NULL,NULL,NULL);
    if(rc!=SQLITE_OK){sqlite3_close(conn);return rc;}
    *(uint64_t*)out=(uint64_t)(uintptr_t)conn;return SQLITE_OK;
}
int32_t nq_sqlite_close(uint64_t h){return h?sqlite3_close(db(h)):SQLITE_MISUSE;}
int32_t nq_sqlite_prepare(uint64_t h,const char *sql,void *out) {
    if(!h||!sql||!out)return SQLITE_MISUSE;
    *(uint64_t*)out=0;sqlite3_stmt *s=NULL;const char *tail=NULL;
    int rc=sqlite3_prepare_v2(db(h),sql,-1,&s,&tail);
    if(rc!=SQLITE_OK){if(s)sqlite3_finalize(s);return rc;}
    while(tail && *tail && isspace((unsigned char)*tail)) ++tail;
    if(!s || (tail&&*tail)){if(s)sqlite3_finalize(s);return SQLITE_MISUSE;}
    *(uint64_t*)out=(uint64_t)(uintptr_t)s;return SQLITE_OK;
}
int32_t nq_sqlite_bind_i64(uint64_t s,int32_t i,int64_t v){return s?sqlite3_bind_int64(stmt(s),i,v):SQLITE_MISUSE;}
int32_t nq_sqlite_bind_text(uint64_t s,int32_t i,void *p,size_t n){
    if(!s||(!p&&n)||n>INT_MAX)return SQLITE_MISUSE;
    return sqlite3_bind_text(stmt(s),i,n?(const char*)p:"",(int)n,SQLITE_TRANSIENT);
}
int32_t nq_sqlite_bind_null(uint64_t s,int32_t i){return s?sqlite3_bind_null(stmt(s),i):SQLITE_MISUSE;}
int32_t nq_sqlite_step(uint64_t s){return s?sqlite3_step(stmt(s)):SQLITE_MISUSE;}
int32_t nq_sqlite_reset(uint64_t s){if(!s)return SQLITE_MISUSE;int rc=sqlite3_reset(stmt(s));int rc2=sqlite3_clear_bindings(stmt(s));return rc!=SQLITE_OK?rc:rc2;}
int32_t nq_sqlite_finalize(uint64_t s){return s?sqlite3_finalize(stmt(s)):SQLITE_MISUSE;}
int32_t nq_sqlite_column_i64(uint64_t s,int32_t i,void *out){
    if(!s||!out||i<0||i>=sqlite3_column_count(stmt(s))||!sqlite3_data_count(stmt(s)))return SQLITE_MISUSE;
    if(sqlite3_column_type(stmt(s),i)!=SQLITE_INTEGER)return SQLITE_MISMATCH;
    *(int64_t*)out=sqlite3_column_int64(stmt(s),i);return SQLITE_OK;
}
int32_t nq_sqlite_transaction(uint64_t h,int32_t op){
    if(!h)return SQLITE_MISUSE;
    const char *sql=op==0?"BEGIN IMMEDIATE":op==1?"COMMIT":op==2?"ROLLBACK":NULL;
    return sql?sqlite3_exec(db(h),sql,NULL,NULL,NULL):SQLITE_MISUSE;
}
