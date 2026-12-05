import type { ComponentProps } from 'react'
import type { LucideIcon } from 'lucide-react'
import type { ResolvedAction } from '../../content/contracts'
import ManagedLink from './ManagedLink'
import { Button } from './ui/button'

type ButtonProps = ComponentProps<typeof Button>

type Style = {
  variant?: ButtonProps['variant']
  leading?: LucideIcon
  trailing?: LucideIcon
}

export default function ActionButtons({ actions, styles, size, className, variant = 'outline', trailing }: {
  actions?: ResolvedAction[]
  styles?: Record<string, Style>
  size?: ButtonProps['size']
  className?: string
  variant?: ButtonProps['variant']
  trailing?: LucideIcon
}) {
  return actions?.filter(action => action.href).map(action => {
    const style = styles?.[action.id]
    const Leading = style?.leading
    const Trailing = style?.trailing ?? trailing
    return (
      <Button key={action.id} variant={style?.variant ?? variant} size={size} className={className} asChild>
        <ManagedLink action={action}>
          {Leading && <Leading className="mr-2 size-4" aria-hidden="true" />}
          {action.label}
          {Trailing && <Trailing className="ml-2 size-4" aria-hidden="true" />}
        </ManagedLink>
      </Button>
    )
  })
}
