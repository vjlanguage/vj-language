import React, { useRef } from 'react'
import { motion, useInView, useReducedMotion } from 'framer-motion'
import type { Variants } from 'framer-motion'
import { cn } from '@/lib/utils'

interface AnimatedSectionProps {
  children: React.ReactNode
  className?: string
  animation?: 'fade' | 'slideUp' | 'slideLeft' | 'slideRight' | 'scale'
  delay?: number
  duration?: number
  stagger?: number
  id?: string
}

const AnimatedSection: React.FC<AnimatedSectionProps> = ({
  children,
  className,
  animation = 'fade',
  delay = 0,
  duration = 0.6,
  stagger = 0.1,
  id
}) => {
  const reduceMotion = useReducedMotion()
  const ref = useRef(null)
  const isInView = useInView(ref, { 
    once: true, 
    amount: 'some',
    margin: '-100px'
  })

  const getVariants = (): Variants => {
    const baseTransition = {
      duration,
      delay,
      ease: [0.25, 0.25, 0, 1] as const
    }

    switch (animation) {
      case 'slideUp':
        return {
          hidden: { opacity: 0, y: 60 },
          visible: { 
            opacity: 1, 
            y: 0,
            transition: baseTransition
          }
        }
      case 'slideLeft':
        return {
          hidden: { opacity: 0, x: 60 },
          visible: { 
            opacity: 1, 
            x: 0,
            transition: baseTransition
          }
        }
      case 'slideRight':
        return {
          hidden: { opacity: 0, x: -60 },
          visible: { 
            opacity: 1, 
            x: 0,
            transition: baseTransition
          }
        }
      case 'scale':
        return {
          hidden: { opacity: 0, scale: 0.8 },
          visible: { 
            opacity: 1, 
            scale: 1,
            transition: baseTransition
          }
        }
      default: // fade
        return {
          hidden: { opacity: 0 },
          visible: { 
            opacity: 1,
            transition: baseTransition
          }
        }
    }
  }

  const containerVariants = {
    hidden: {},
    visible: {
      transition: {
        staggerChildren: stagger
      }
    }
  }

  return (
    <motion.section
      ref={ref}
      variants={containerVariants}
      initial={reduceMotion ? false : "hidden"}
      animate={reduceMotion || isInView ? "visible" : "hidden"}
      id={id}
      className={cn("relative", className)}
    >
      <motion.div variants={getVariants()}>
        {children}
      </motion.div>
    </motion.section>
  )
}

export default AnimatedSection
