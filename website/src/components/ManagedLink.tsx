import type { ComponentPropsWithRef, MouseEventHandler } from 'react'
import { Link } from 'react-router-dom'
import type { ResolvedAction } from '../../content/contracts'

type ManagedLinkProps = Omit<ComponentPropsWithRef<'a'>, 'href' | 'target' | 'rel'> & {
  action?: ResolvedAction
  onClick?: MouseEventHandler<HTMLAnchorElement>
}

export default function ManagedLink({ action, children, ...props }: ManagedLinkProps) {
  if (!action?.href) return null

  if (action.target.kind === 'route' && !action.newTab) {
    return <Link {...props} to={action.href}>{children ?? action.label}</Link>
  }

  return (
    <a
      {...props}
      href={action.href}
      target={action.newTab ? '_blank' : undefined}
      rel={action.newTab ? 'noopener noreferrer' : undefined}
    >
      {children ?? action.label}
    </a>
  )
}
