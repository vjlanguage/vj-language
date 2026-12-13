FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
    PLAYWRIGHT_BROWSERS_PATH=/ms-playwright

RUN apt-get update \
    && apt-get install -y --no-install-recommends nginx curl apache2-utils python3 libcurl4t64 ca-certificates nodejs npm \
    && npm install --prefix /opt/playwright playwright@1.56.1 \
    && node /opt/playwright/node_modules/playwright/cli.js install --with-deps chromium \
    && rm -rf /var/lib/apt/lists/* /root/.npm

ENV PLAYWRIGHT_PATH=/opt/playwright/node_modules/playwright
