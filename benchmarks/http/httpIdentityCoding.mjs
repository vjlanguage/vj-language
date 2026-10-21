// Identity coding is the shared raw transport contract, before app admission.
export function rejectContentCoding(response) {
  return response.status(415).set("Accept-Encoding", "identity")
    .set("Content-Length", "28").set("Connection", "close").end("unsupported content encoding");
}
export function identityContentCoding(request, response, next) {
  let seen = false;
  for (let index = 0; index < request.rawHeaders.length; index += 2) {
    if (request.rawHeaders[index].toLowerCase() !== "content-encoding") continue;
    if (seen || !/^[ \t]*identity[ \t]*$/i.test(request.rawHeaders[index + 1])) return rejectContentCoding(response);
    seen = true;
  }
  return next();
}
