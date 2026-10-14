import queries from "./nodeVjblogHealthQueries.cjs";

export const { healthSchemaSql, healthCountsSql, prepareHealthQueries } = queries;

export async function readHealthProbe(readOne) {
  const tables = await readOne(healthSchemaSql);
  const probe = { ...tables, admin_user_count: 0, published_post_count: 0,
    site_title_present: 0, schema_version: 0 };
  if (Number(tables.users_table) > 0 && Number(tables.posts_table) > 0 &&
      Number(tables.pages_table) > 0 && Number(tables.settings_table) > 0 &&
      Number(tables.migrations_table) > 0) {
    Object.assign(probe, await readOne(healthCountsSql));
  }
  return probe;
}
