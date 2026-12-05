import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { QueryClientProvider } from '@tanstack/react-query'
import { RouterProvider } from '@tanstack/react-router'
import { Toaster } from 'sonner'
import { authQueryClient } from '@/lib/query'
import { router } from '@/router'
import '@/styles/index.css'

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <QueryClientProvider client={authQueryClient}>
      <RouterProvider router={router} />
      <Toaster position='top-right' offset={{ top: 76, right: 16 }} mobileOffset={{ top: 76, left: 12, right: 12 }} closeButton />
    </QueryClientProvider>
  </StrictMode>,
)
