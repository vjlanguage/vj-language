import type { ReactNode } from 'react'
import { cn } from '@/lib/utils'

interface GradientTextProps {
  children: ReactNode
  className?: string
  animate?: boolean
}

export default function GradientText({ children, className, animate }: GradientTextProps) {
  return <span className={cn('vj-heading', animate && 'vj-heading-sweep', className)}>{children}</span>
}
