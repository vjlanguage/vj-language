import React from 'react'
import { motion } from 'framer-motion'
import { cn } from '@/lib/utils'

interface GradientTextProps {
  children: React.ReactNode
  className?: string
  animate?: boolean
}

const GradientText: React.FC<GradientTextProps> = ({
  children,
  className,
  animate = false
}) => {
  const baseClasses = "bg-gradient-to-r from-vj-blue-500 via-vj-purple-500 to-vj-red-500 bg-clip-text text-transparent font-bold"
  
  if (animate) {
    return (
      <motion.span
        className={cn(baseClasses, className)}
        animate={{
          backgroundPosition: ['0% 50%', '100% 50%', '0% 50%']
        }}
        transition={{
          duration: 3,
          repeat: Infinity,
          ease: 'easeInOut'
        }}
        style={{
          backgroundSize: '200% 200%'
        }}
      >
        {children}
      </motion.span>
    )
  }

  return (
    <span className={cn(baseClasses, className)}>
      {children}
    </span>
  )
}

export default GradientText