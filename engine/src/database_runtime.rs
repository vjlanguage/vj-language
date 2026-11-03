//! SQLite operations hosted on the shared process Tokio runtime.

use std::collections::HashMap;
use std::str::FromStr;
use std::sync::Arc;
use std::time::Duration;

use sqlx::Transaction;
use sqlx::sqlite::{Sqlite, SqliteConnectOptions, SqlitePool, SqlitePoolOptions, SqliteRow};
use sqlx::{AssertSqlSafe, Row, TypeInfo, ValueRef};
use tokio::sync::{Mutex, RwLock};

use crate::execution::HostValue;
use crate::types::ExternalNominalType;

pub(crate) type Pools = Arc<RwLock<HashMap<i64, SqlitePool>>>;
pub(crate) type Transactions = Arc<Mutex<HashMap<i64, (i64, Transaction<'static, Sqlite>)>>>;

// The Database capability is shared by concurrent HTTP handlers.  A pool
// smaller than the runtime's logical connection/worker capacity turns normal
// burst concurrency into host-level "no available connection" failures,
// bypassing the API's response-policy boundary. Keep this bound aligned with
// the native database handle capacity instead of hiding a smaller limit here.
const DEFAULT_SQLITE_MAX_CONNECTIONS: u32 = 32;

pub(crate) async fn open(pools: &Pools, token: i64, url: String) -> Result<HostValue, String> {
    let max_connections = if url.contains(":memory:") {
        1
    } else {
        DEFAULT_SQLITE_MAX_CONNECTIONS
    };
    let options = SqliteConnectOptions::from_str(&url)
        .map_err(|error| format!("invalid SQLite URL: {error}"))?
        .create_if_missing(true)
        .busy_timeout(Duration::from_secs(5));
    let pool = SqlitePoolOptions::new()
        .max_connections(max_connections)
        .connect_with(options)
        .await
        .map_err(|error| format!("could not open SQLite database: {error}"))?;
    pools.write().await.insert(token, pool);
    Ok(HostValue::Struct {
        nominal: database_key(),
        fields: vec![("token".to_owned(), HostValue::Integer(token))],
    })
}

pub(crate) async fn query(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    let pool = get_pool(pools, token).await?;
    let mut statement = sqlx::query(AssertSqlSafe(&*sql));
    for parameter in parameters {
        statement = bind_parameter(statement, parameter)?;
    }
    let rows = statement
        .fetch_all(&pool)
        .await
        .map_err(|error| format!("SQLite query failed: {error}"))?;
    let rows = rows
        .iter()
        .map(|row| {
            (0..row.len())
                .map(|index| sqlite_value(row, index))
                .collect::<Result<Vec<_>, _>>()
        })
        .collect::<Result<Vec<_>, _>>()?;
    Ok(HostValue::Array(
        rows.into_iter().map(HostValue::Array).collect(),
    ))
}

/// Execute a best-effort read whose caller intentionally recovers from every
/// database failure by selecting an explicit fallback value.
pub(crate) async fn query_or_null(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> HostValue {
    query(pools, token, sql, parameters)
        .await
        .unwrap_or(HostValue::Null)
}

pub(crate) async fn execute(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    let pool = get_pool(pools, token).await?;
    let mut statement = sqlx::query(AssertSqlSafe(&*sql));
    for parameter in parameters {
        statement = bind_parameter(statement, parameter)?;
    }
    let result = statement
        .execute(&pool)
        .await
        .map_err(|error| format!("SQLite execute failed: {error}"))?;
    let changes = i64::try_from(result.rows_affected())
        .map_err(|_| "SQLite affected-row count exceeds VJ int range".to_owned())?;
    Ok(HostValue::Integer(changes))
}

/// Execute a statement whose caller intentionally maps any database failure.
pub(crate) async fn execute_or_null(
    pools: &Pools,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> HostValue {
    match execute(pools, token, sql, parameters).await {
        Ok(HostValue::Integer(changes)) => HostValue::Integer(changes),
        Ok(_) => HostValue::Null,
        Err(_) => HostValue::Null,
    }
}

pub(crate) async fn begin(
    pools: &Pools,
    transactions: &Transactions,
    database_token: i64,
    transaction_token: i64,
) -> Result<HostValue, String> {
    let pool = get_pool(pools, database_token).await?;
    let transaction = pool
        .begin()
        .await
        .map_err(|error| format!("SQLite transaction begin failed: {error}"))?;
    transactions
        .lock()
        .await
        .insert(transaction_token, (database_token, transaction));
    Ok(HostValue::Struct {
        nominal: transaction_key(),
        fields: vec![("token".to_owned(), HostValue::Integer(transaction_token))],
    })
}

pub(crate) async fn query_transaction(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    let mut transactions = transactions.lock().await;
    let (_, transaction) = transactions
        .get_mut(&token)
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    let mut statement = sqlx::query(AssertSqlSafe(&*sql));
    for parameter in parameters {
        statement = bind_parameter(statement, parameter)?;
    }
    let rows = statement
        .fetch_all(&mut **transaction)
        .await
        .map_err(|error| format!("SQLite transaction query failed: {error}"))?;
    let rows = rows
        .iter()
        .map(|row| {
            (0..row.len())
                .map(|index| sqlite_value(row, index))
                .collect::<Result<Vec<_>, _>>()
        })
        .collect::<Result<Vec<_>, _>>()?;
    Ok(HostValue::Array(
        rows.into_iter().map(HostValue::Array).collect(),
    ))
}

pub(crate) async fn query_transaction_or_null(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> HostValue {
    query_transaction(transactions, token, sql, parameters)
        .await
        .unwrap_or(HostValue::Null)
}

pub(crate) async fn execute_transaction(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> Result<HostValue, String> {
    let mut transactions = transactions.lock().await;
    let (_, transaction) = transactions
        .get_mut(&token)
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    let mut statement = sqlx::query(AssertSqlSafe(&*sql));
    for parameter in parameters {
        statement = bind_parameter(statement, parameter)?;
    }
    let result = statement
        .execute(&mut **transaction)
        .await
        .map_err(|error| format!("SQLite transaction execute failed: {error}"))?;
    let changes = i64::try_from(result.rows_affected())
        .map_err(|_| "SQLite affected-row count exceeds VJ int range".to_owned())?;
    Ok(HostValue::Integer(changes))
}

pub(crate) async fn execute_transaction_or_null(
    transactions: &Transactions,
    token: i64,
    sql: String,
    parameters: Vec<HostValue>,
) -> HostValue {
    match execute_transaction(transactions, token, sql, parameters).await {
        Ok(HostValue::Integer(changes)) => HostValue::Integer(changes),
        Ok(_) | Err(_) => HostValue::Null,
    }
}

pub(crate) async fn finish_transaction(
    transactions: &Transactions,
    token: i64,
    commit: bool,
) -> Result<HostValue, String> {
    let (_, transaction) = transactions
        .lock()
        .await
        .remove(&token)
        .ok_or_else(|| "SQLite transaction capability is stale or invalid".to_owned())?;
    if commit {
        transaction
            .commit()
            .await
            .map_err(|error| format!("SQLite transaction commit failed: {error}"))?;
    } else {
        transaction
            .rollback()
            .await
            .map_err(|error| format!("SQLite transaction rollback failed: {error}"))?;
    }
    Ok(HostValue::Null)
}

pub(crate) async fn close(
    pools: &Pools,
    transactions: &Transactions,
    token: i64,
) -> Result<HostValue, String> {
    let open_transactions = {
        let mut transactions = transactions.lock().await;
        let tokens = transactions
            .iter()
            .filter_map(|(tx_token, (database_token, _))| {
                (*database_token == token).then_some(*tx_token)
            })
            .collect::<Vec<_>>();
        tokens
            .into_iter()
            .filter_map(|tx_token| transactions.remove(&tx_token).map(|(_, tx)| tx))
            .collect::<Vec<_>>()
    };
    for transaction in open_transactions {
        transaction
            .rollback()
            .await
            .map_err(|error| format!("SQLite transaction rollback during close failed: {error}"))?;
    }
    let pool = pools
        .write()
        .await
        .remove(&token)
        .ok_or_else(|| "SQLite database capability is stale or invalid".to_owned())?;
    tokio::time::timeout(Duration::from_secs(5), pool.close())
        .await
        .map_err(|_| "timed out waiting for SQLite pool users to finish".to_owned())?;
    Ok(HostValue::Null)
}

pub(crate) async fn close_all(pools: &Pools, transactions: &Transactions) {
    let open_transactions = std::mem::take(&mut *transactions.lock().await);
    for (_, (_, transaction)) in open_transactions {
        let _ = transaction.rollback().await;
    }
    let remaining = std::mem::take(&mut *pools.write().await);
    for (_, pool) in remaining {
        let _ = tokio::time::timeout(Duration::from_secs(5), pool.close()).await;
    }
}

async fn get_pool(pools: &Pools, token: i64) -> Result<SqlitePool, String> {
    pools
        .read()
        .await
        .get(&token)
        .cloned()
        .ok_or_else(|| "SQLite database capability is stale or invalid".to_owned())
}

fn sqlite_value(row: &SqliteRow, index: usize) -> Result<HostValue, String> {
    let value = row.try_get_raw(index).map_err(|error| error.to_string())?;
    if value.is_null() {
        return Ok(sql_value("Null", Vec::new()));
    }
    // SQLite is dynamically typed. Query expressions such as COUNT, COALESCE,
    // and CASE may not have a useful declared column type, so decode from the
    // current row value's storage class instead of statement column metadata.
    let (variant, payload) = match value.type_info().name() {
        "INTEGER" => (
            "Integer",
            HostValue::Integer(row.try_get(index).map_err(|error| error.to_string())?),
        ),
        "REAL" => (
            "Float",
            HostValue::Float(row.try_get(index).map_err(|error| error.to_string())?),
        ),
        "TEXT" => (
            "String",
            HostValue::String(Arc::from(
                row.try_get::<String, _>(index)
                    .map_err(|error| error.to_string())?,
            )),
        ),
        name => {
            return Err(format!(
                "SQLite result column has unsupported type '{name}'"
            ));
        }
    };
    Ok(sql_value(variant, vec![payload]))
}

fn bind_parameter<'q>(
    query: sqlx::query::Query<'q, sqlx::Sqlite, sqlx::sqlite::SqliteArguments>,
    value: HostValue,
) -> Result<sqlx::query::Query<'q, sqlx::Sqlite, sqlx::sqlite::SqliteArguments>, String> {
    let HostValue::Enum {
        nominal,
        variant,
        payload,
    } = value
    else {
        return Err("SQLite parameter must use std.db.SqlValue".to_owned());
    };
    if nominal.module != "std.db" || nominal.name != "SqlValue" {
        return Err("SQLite parameter has the wrong nominal type".to_owned());
    }
    match (variant.as_str(), payload.as_slice()) {
        ("Null", []) => Ok(query.bind(Option::<i64>::None)),
        ("Bool", [HostValue::Boolean(value)]) => Ok(query.bind(i64::from(*value))),
        ("Integer", [HostValue::Integer(value)]) => Ok(query.bind(*value)),
        ("Float", [HostValue::Float(value)]) if value.is_finite() => Ok(query.bind(*value)),
        ("Float", [HostValue::Float(_)]) => {
            Err("SQLite parameters cannot contain non-finite floats".to_owned())
        }
        ("String", [HostValue::String(value)]) => Ok(query.bind(value.to_string())),
        _ => Err("SQLite parameter has an invalid std.db.SqlValue payload".to_owned()),
    }
}

fn sql_value(variant: &str, payload: Vec<HostValue>) -> HostValue {
    HostValue::Enum {
        nominal: ExternalNominalType {
            module: "std.db".to_owned(),
            name: "SqlValue".to_owned(),
        },
        variant: variant.to_owned(),
        payload,
    }
}

fn database_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.db".to_owned(),
        name: "Database".to_owned(),
    }
}

fn transaction_key() -> ExternalNominalType {
    ExternalNominalType {
        module: "std.db".to_owned(),
        name: "Transaction".to_owned(),
    }
}
