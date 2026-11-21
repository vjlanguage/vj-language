export function requestedPublicPage(params: URLSearchParams, parameter = "page") {
  const values = params.getAll(parameter);
  return values.length === 1 && /^\d{1,9}$/.test(values[0]) ? Math.max(1, Number(values[0])) : 1;
}

export function publicPageQuery(params: URLSearchParams, page: number, parameter = "page") {
  const next = new URLSearchParams(params);
  if (page > 1) next.set(parameter, String(page));
  else next.delete(parameter);
  return next;
}
