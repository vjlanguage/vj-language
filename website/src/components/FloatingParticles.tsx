import React from 'react'
import { motion } from 'framer-motion'

interface FloatingParticlesProps {
  count?: number
  className?: string
}

const FloatingParticles: React.FC<FloatingParticlesProps> = ({
  count = 50,
  className = ""
}) => {
  const particles = Array.from({ length: count }, (_, i) => ({
    id: i,
    x: (i * 37) % 100,
    y: (i * 53) % 100,
    size: ((i * 17) % 40) / 10 + 1,
    duration: (i * 23) % 20 + 10,
    delay: ((i * 11) % 50) / 10,
    drift: (i * 29) % 20 - 10
  }))

  return (
    <div className={`absolute inset-0 overflow-hidden pointer-events-none ${className}`}>
      {particles.map((particle) => (
        <motion.div
          key={particle.id}
          className="absolute rounded-full opacity-20"
          style={{
            left: `${particle.x}%`,
            top: `${particle.y}%`,
            width: particle.size,
            height: particle.size,
            background: `linear-gradient(45deg, 
              hsl(var(--primary)), 
              hsl(var(--vj-blue-500)), 
              hsl(var(--vj-purple-500))
            )`
          }}
          animate={{
            y: [0, -30, 0],
            x: [0, particle.drift, 0],
            opacity: [0.1, 0.3, 0.1],
            scale: [1, 1.2, 1]
          }}
          transition={{
            duration: particle.duration,
            delay: particle.delay,
            repeat: Infinity,
            ease: "easeInOut"
          }}
        />
      ))}
    </div>
  )
}

export default FloatingParticles
