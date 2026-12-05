import { CancelledError, QueryClientProvider, useMutation, useQuery, useQueryClient } from '@tanstack/react-query'
import { Link, Outlet, useMatchRoute } from '@tanstack/react-router'
import { ArchiveIcon, ExternalLinkIcon, FilesIcon, FileTextIcon, LinkIcon, LogOutIcon, PackageIcon, Settings2Icon } from 'lucide-react'
import { toast } from 'sonner'
import { Brand } from '@/components/brand'
import { Login } from '@/components/login'
import { Failure, Loading } from '@/components/status'
import { Separator } from '@/components/ui/separator'
import {
  Sidebar,
  SidebarContent,
  SidebarFooter,
  SidebarGroup,
  SidebarGroupContent,
  SidebarGroupLabel,
  SidebarHeader,
  SidebarInset,
  SidebarMenu,
  SidebarMenuButton,
  SidebarMenuItem,
  SidebarProvider,
  SidebarTrigger,
  useSidebar,
} from '@/components/ui/sidebar'
import { logout } from '@/lib/api'
import { authMutationOptions, authQueryClient, clearSession, isCurrentSession, sessionQuery, useAuthPending } from '@/lib/query'

const contentLinks = [
  { to: '/pages', icon: FilesIcon, label: 'Pages' },
  { to: '/$collection', icon: FileTextIcon, label: 'Blog posts' },
  { to: '/releases', icon: PackageIcon, label: 'Releases' },
  { to: '/resources', icon: ArchiveIcon, label: 'Resource library' },
] as const

const websiteLinks = [
  { to: '/settings', icon: Settings2Icon, label: 'Site settings' },
  { to: '/destinations', icon: LinkIcon, label: 'Destinations' },
] as const

export function AdminShell() {
  const session = useQuery(sessionQuery)

  if (session.data === undefined) {
    return (
      <main className='mx-auto w-full max-w-sm p-6'>
        {session.isPending
          ? <Loading>Loading session…</Loading>
          : <Failure error={session.error} retry={() => void session.refetch()} />}
      </main>
    )
  }

  if (!session.data) return <Login />

  return (
    <QueryClientProvider key={session.data.generation} client={session.data.client}>
      <SidebarProvider defaultOpen={!document.cookie.split('; ').includes('sidebar_state=false')}>
        <a href='#admin-content' className='sr-only focus:not-sr-only focus:fixed focus:top-3 focus:left-3 focus:z-50 focus:rounded-md focus:bg-card focus:p-3'>
          Skip to content
        </a>
        <AdminSidebar />
        <SidebarInset className='min-w-0'>
          <header className='flex h-16 items-center justify-between gap-3 border-b bg-card px-4 sm:px-8'>
            <div className='flex min-w-0 items-center gap-3'>
              <SidebarTrigger className='size-9' />
              <Separator orientation='vertical' className='h-5!' />
              <span className='truncate text-sm font-medium'>Website administration</span>
            </div>
            <div className='flex min-w-0 items-center gap-2 text-sm text-muted-foreground'>
              <span className='size-2 shrink-0 rounded-full bg-published' aria-hidden='true' />
              <span className='truncate'>{session.data.user.username}</span>
            </div>
          </header>
          <main id='admin-content' className='mx-auto w-full max-w-6xl px-4 py-7 sm:px-8 sm:py-9' tabIndex={-1}>
            <Outlet />
          </main>
        </SidebarInset>
      </SidebarProvider>
    </QueryClientProvider>
  )
}

function AdminSidebar() {
  const matchRoute = useMatchRoute()
  const { setOpenMobile } = useSidebar()
  const client = useQueryClient()
  const authPending = useAuthPending()
  const mutation = useMutation({
    ...authMutationOptions,
    mutationFn: () => {
      if (!isCurrentSession(client)) throw new CancelledError()
      return logout()
    },
    onSuccess: () => clearSession(client),
    onError: (error) => {
      if (isCurrentSession(client)) toast.error(error.message)
    },
  }, authQueryClient)

  return (
    <Sidebar collapsible='icon'>
      <SidebarHeader className='h-16 justify-center px-4 group-data-[collapsible=icon]:px-1.5'>
        <Brand compact />
      </SidebarHeader>
      <SidebarContent className='px-2 pt-4 group-data-[collapsible=icon]:px-0'>
        <nav aria-label='Website administration'>
          <SidebarGroup>
            <SidebarGroupLabel className='uppercase tracking-widest text-muted-foreground'>Content</SidebarGroupLabel>
            <SidebarGroupContent>
              <SidebarMenu className='gap-1'>
                {contentLinks.map(({ to, icon: Icon, label }) => (
                  <SidebarMenuItem key={to}>
                    <SidebarMenuButton
                      asChild
                      isActive={Boolean(to === '/$collection' ? matchRoute({ to, params: { collection: 'posts' }, fuzzy: true }) : matchRoute({ to, fuzzy: true }))}
                      tooltip={label}
                      className='h-10 gap-3 data-[active=true]:font-semibold'
                    >
                      {to === '/$collection' ? (
                        <Link to={to} params={{ collection: 'posts' }} onClick={() => setOpenMobile(false)}>
                          <Icon aria-hidden='true' /> <span>{label}</span>
                        </Link>
                      ) : (
                        <Link to={to} onClick={() => setOpenMobile(false)}>
                          <Icon aria-hidden='true' /> <span>{label}</span>
                        </Link>
                      )}
                    </SidebarMenuButton>
                  </SidebarMenuItem>
                ))}
              </SidebarMenu>
            </SidebarGroupContent>
          </SidebarGroup>
          <SidebarGroup>
            <SidebarGroupLabel className='uppercase tracking-widest text-muted-foreground'>Website</SidebarGroupLabel>
            <SidebarGroupContent>
              <SidebarMenu className='gap-1'>
                {websiteLinks.map(({ to, icon: Icon, label }) => (
                  <SidebarMenuItem key={to}>
                    <SidebarMenuButton asChild isActive={Boolean(matchRoute({ to }))} tooltip={label}
                      className='h-10 gap-3 data-[active=true]:font-semibold'>
                      <Link to={to} onClick={() => setOpenMobile(false)}>
                        <Icon aria-hidden='true' /> <span>{label}</span>
                      </Link>
                    </SidebarMenuButton>
                  </SidebarMenuItem>
                ))}
                <SidebarMenuItem>
                  <SidebarMenuButton asChild tooltip='View website' className='h-10 gap-3'>
                    <a href='/'><ExternalLinkIcon aria-hidden='true' /> <span>View website</span></a>
                  </SidebarMenuButton>
                </SidebarMenuItem>
              </SidebarMenu>
            </SidebarGroupContent>
          </SidebarGroup>
        </nav>
      </SidebarContent>
      <SidebarFooter className='border-t px-4 py-3 group-data-[collapsible=icon]:px-2'>
        <SidebarMenu>
          <SidebarMenuItem>
            <SidebarMenuButton
              type='button'
              tooltip='Sign out'
              onClick={() => mutation.mutate()}
              disabled={authPending}
              className='h-10 gap-3'
            >
              <LogOutIcon aria-hidden='true' /> <span>{mutation.isPending ? 'Signing out…' : 'Sign out'}</span>
            </SidebarMenuButton>
          </SidebarMenuItem>
        </SidebarMenu>
      </SidebarFooter>
    </Sidebar>
  )
}
