import { Globe } from 'lucide-react'
import { Badge } from './ui/badge'

export default function HeroBadges({ badges, blog = false }: { badges?: string[]; blog?: boolean }) {
  return badges?.map((badge, index) => blog && index === 1 ? (
    <div key={index} className="inline-flex items-center gap-2 rounded-full border border-border/70 px-3 py-1 text-xs text-muted-foreground">
      <Globe className="size-3.5" aria-hidden="true" />
      <span>{badge}</span>
    </div>
  ) : (
    <Badge key={index} variant={index === 0 ? 'vj' : 'outline'} className={blog ? undefined : 'text-sm'}>
      {badge}
    </Badge>
  ))
}
