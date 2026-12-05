import {
  AlertCircle, AlertTriangle, ArrowRight, ArrowUpRight, BadgeCheck, BookOpen, Box, Boxes, Bug, Calendar, CheckCircle, CheckCircle2, CircleCheck, Code, Code2, Cog, Cpu, Database, Download, ExternalLink, FileCode, FileCode2, FileSearch, FileText, Flag, FlaskConical, FolderTree, Gauge, GitBranch, GitCommitHorizontal, GitPullRequest, Github, Globe, Heart, Keyboard, Layers, LayoutTemplate, Library, ListChecks, Lock, LockKeyhole, Map, MessageCircle, MessageSquare, Network, Package, PackageCheck, PanelsTopLeft, PlayCircle, Rocket, Route, Rss, Scale, Settings, Shield, ShieldAlert, ShieldCheck, Sparkles, Tag, Terminal, TriangleAlert, Users, Wrench, Zap
} from 'lucide-react'
import type { IconId } from '../../content/contracts'

const icons = {
  AlertCircle, AlertTriangle, ArrowRight, ArrowUpRight, BadgeCheck, BookOpen, Box, Boxes, Bug, Calendar, CheckCircle, CheckCircle2, CircleCheck, Code, Code2, Cog, Cpu, Database, Download, ExternalLink, FileCode, FileCode2, FileSearch, FileText, Flag, FlaskConical, FolderTree, Gauge, GitBranch, GitCommitHorizontal, GitPullRequest, Github, Globe, Heart, Keyboard, Layers, LayoutTemplate, Library, ListChecks, Lock, LockKeyhole, Map, MessageCircle, MessageSquare, Network, Package, PackageCheck, PanelsTopLeft, PlayCircle, Rocket, Route, Rss, Scale, Settings, Shield, ShieldAlert, ShieldCheck, Sparkles, Tag, Terminal, TriangleAlert, Users, Wrench, Zap,
}

export function ContentIcon({ icon, className }: { icon?: IconId; className?: string }) {
  if (!icon) return null
  const Icon = icons[icon]
  return <Icon className={className} aria-hidden="true" />
}
