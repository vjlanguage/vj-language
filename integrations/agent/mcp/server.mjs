#!/usr/bin/env node
import { readFile } from 'node:fs/promises';
import { McpServer } from '@modelcontextprotocol/server';
import { serveStdio } from '@modelcontextprotocol/server/stdio';
import { z } from 'zod';

const snapshot = JSON.parse(await readFile(new URL('./docs.json', import.meta.url), 'utf8'));
const { release, indexUrl, releaseUrl, pages } = snapshot;
const metadata = { release, indexUrl, releaseUrl, pageCount: pages.length };
const documentIndex = pages.map(({ title, url, section }) => ({ title, url, section }));
const byUrl = new Map(pages.map(page => [page.url, page]));
const payload = value => ({ content: [{ type: 'text', text: JSON.stringify(value) }] });

serveStdio(() => {
  const server = new McpServer({ name: 'vj-docs', version: release.slice(1) });
  server.registerTool('vj_release', {
    description: 'Report the installed VJ release and official documentation locations.',
    annotations: { readOnlyHint: true },
  }, async () => payload(metadata));
  server.registerTool('vj_docs_find', {
    description: 'Search VJ page titles and Markdown in the installed release. Omit query to list all canonical URLs.',
    inputSchema: z.object({ query: z.string().optional() }),
    annotations: { readOnlyHint: true },
  }, async ({ query }) => {
    const terms = query?.toLowerCase().trim().split(/\s+/).filter(Boolean) ?? [];
    const titleMatches = [];
    const contentMatches = [];
    for (const page of documentIndex) {
      const heading = (page.title + ' ' + page.url + ' ' + page.section).toLowerCase();
      if (terms.every(term => heading.includes(term))) {
        titleMatches.push(page);
      } else {
        const markdown = byUrl.get(page.url).markdown.toLowerCase();
        if (terms.every(term => heading.includes(term) || markdown.includes(term))) {
          contentMatches.push(page);
        }
      }
    }
    const matches = [...titleMatches, ...contentMatches];
    return payload({ release, pages: matches });
  });
  server.registerTool('vj_docs_read', {
    description: 'Read the official Markdown snapshot by a canonical URL from vj_docs_find.',
    inputSchema: z.object({ url: z.string() }),
    annotations: { readOnlyHint: true },
  }, async ({ url }) => {
    const page = byUrl.get(url);
    if (!page) {
      return {
        isError: true,
        content: [{ type: 'text', text: 'URL is not in this VJ release. Find it with vj_docs_find.' }],
      };
    }
    return payload({ release, ...page });
  });
  return server;
});
