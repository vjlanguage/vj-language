import type { ComponentPropsWithRef, MouseEventHandler } from 'react'
import { Link } from 'react-router-dom'
import type { ResolvedAction } from '../../content/contracts'

type ManagedLinkProps = Omit<ComponentPropsWithRef<'a'>, 'href' | 'target' | 'rel'> & {
  action?: ResolvedAction
  onClick?: MouseEventHandler<HTMLAnchorElement>
}

export default function ManagedLink({ action, children, ...props }: ManagedLinkProps) {
  if (!action?.href) return null

  const attributes = {
    ...props,
    target: action.newTab ? '_blank' : undefined,
    rel: action.newTab ? 'noopener noreferrer' : undefined,
  }
  const label = children ?? action.label
  return action.target.kind === 'route'
    ? <Link {...attributes} to={action.href}>{label}</Link>
    : <a {...attributes} href={action.href}>{label}</a>
}
