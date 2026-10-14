import http from "node:http";

const port = Number(process.env.BENCHMARK_PORT ?? 39224);

const server = http.createServer((request, response) => {
  const chunks = [];
  request.on("data", chunk => chunks.push(chunk));
  request.on("end", () => {
    const body = Buffer.concat(chunks).toString("utf8");
    if (request.url !== "/native" || (request.method !== "GET" && request.method !== "POST")) {
      response.statusCode = 404;
      response.end();
      return;
    }
    response.writeHead(200, { "content-type": "text/plain" });
    response.end(`${request.method} ${request.url} host=${request.headers.host} body=${body}`);
  });
});

server.listen(port, "127.0.0.1");

function stop() {
  server.close(() => process.exit(0));
}

process.on("SIGTERM", stop);
process.on("SIGINT", stop);
