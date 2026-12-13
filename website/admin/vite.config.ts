import { fileURLToPath, URL } from 'node:url'
import tailwindcss from '@tailwindcss/vite'
import react from '@vitejs/plugin-react'
import { defineConfig } from 'vite'

const proxy = {
  '^/api/(admin|public)(/|$)': process.env.VJ_WEBSITE_API_TARGET ?? 'http://127.0.0.1:8787',
}

export default defineConfig({
  base: '/admin/',
  plugins: [react(), tailwindcss()],
  resolve: {
    alias: { '@': fileURLToPath(new URL('./src', import.meta.url)) },
  },
  build: {
    outDir: '../dist/admin',
    emptyOutDir: true,
    rolldownOptions: {
      output: {
        codeSplitting: {
          groups: [
            { name: 'react', test: /node_modules\/(react|react-dom|scheduler)\// },
            { name: 'validation', test: /node_modules\/zod\// },
          ],
        },
      },
    },
  },
  server: { proxy },
  preview: { proxy },
})
