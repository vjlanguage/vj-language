import React from 'react'
import { motion } from 'framer-motion'
import type { Variants } from 'framer-motion'
import type { IconId } from '../../content/contracts'
import { ContentIcon } from './ContentIcon'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from './ui/card'
import { Badge } from './ui/badge'
import { cn } from '@/lib/utils'

interface FeatureCardProps {
  icon?: IconId
  title: string
  description?: string
  badges?: string[]
  index?: number
  className?: string
  variant?: 'default' | 'glass' | 'gradient'
}

const FeatureCard: React.FC<FeatureCardProps> = ({
  icon,
  title,
  description,
  badges,
  index = 0,
  className,
  variant = 'default'
}) => {
  const variants: Variants = {
    hidden: { 
      opacity: 0, 
      y: 20,
      scale: 0.95
    },
    visible: { 
      opacity: 1, 
      y: 0,
      scale: 1,
      transition: {
        duration: 0.5,
        delay: index * 0.1,
        ease: [0.25, 0.25, 0, 1] as const
      }
    },
    hover: {
      y: -5,
      scale: 1.02,
      transition: {
        duration: 0.2,
        ease: 'easeOut'
      }
    }
  }

  const getCardVariant = () => {
    switch (variant) {
      case 'glass':
        return 'glass border-white/20 bg-white/5 backdrop-blur-xl'
      case 'gradient':
        return 'bg-gradient-to-br from-vj-blue-50 via-vj-purple-50 to-vj-red-50 dark:from-vj-blue-950/20 dark:via-vj-purple-950/20 dark:to-vj-red-950/20'
      default:
        return 'hover:shadow-lg hover:shadow-primary/5'
    }
  }

  return (
    <motion.div
      variants={variants}
      initial="hidden"
      animate="visible"
      whileHover="hover"
      className="h-full"
    >
      <Card className={cn(
        'group h-full transition-all duration-300 border-border/50',
        getCardVariant(),
        className
      )}>
        <CardHeader className="pb-4">
          <div className="flex items-center gap-4 mb-3">
            <motion.div 
              className="p-3 bg-primary/10 rounded-xl group-hover:bg-primary/20 transition-colors duration-300"
              whileHover={{ rotate: 5, scale: 1.1 }}
              transition={{ duration: 0.2 }}
            >
              <ContentIcon icon={icon} className="w-6 h-6 text-primary" />
            </motion.div>
            <div className="flex flex-wrap gap-2">
              {badges?.map((badge, index) => <Badge key={index} variant="outline" className="text-xs">{badge}</Badge>)}
            </div>
          </div>
          <CardTitle className="text-xl group-hover:text-primary transition-colors duration-300">
            {title}
          </CardTitle>
        </CardHeader>
        <CardContent>
          <CardDescription className="text-base leading-relaxed">
            {description}
          </CardDescription>
        </CardContent>
      </Card>
    </motion.div>
  )
}

export default FeatureCard
