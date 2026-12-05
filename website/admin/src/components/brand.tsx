export function Brand({ compact = false }: { compact?: boolean }) {
  return (
    <div className='flex items-center gap-3'>
      <img src={`${import.meta.env.BASE_URL}mark.svg`} alt='' className='size-9 shrink-0' />
      <div className={compact ? 'group-data-[collapsible=icon]:sr-only' : ''}>
        <div className='whitespace-nowrap text-sm font-semibold leading-5'>VJ Language</div>
        <div className='whitespace-nowrap text-xs text-muted-foreground'>Site administration</div>
      </div>
    </div>
  )
}
