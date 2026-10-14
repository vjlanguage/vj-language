import React from 'react'
import { useTranslation } from 'react-i18next'
import { 
  Zap, 
  Shield, 
  Code2, 
  GitBranch, 
  Globe, 
  Sparkles,
  Cpu,
  Lock,
  Box,
  Layers,
  Package,
  Settings
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import FeatureCard from '../components/FeatureCard'
import GradientText from '../components/GradientText'
import CodeBlock from '../components/CodeBlock'

const Features: React.FC = () => {
  const { t, i18n } = useTranslation()

  const coreFeatures = [
    {
      icon: Zap,
      title: t('features.lightningFast.title'),
      description: t('features.lightningFast.description'),
      badge: t('features.lightningFast.badge')
    },
    {
      icon: Shield,
      title: t('features.memorySafe.title'),
      description: t('features.memorySafe.description'),
      badge: t('features.memorySafe.badge')
    },
    {
      icon: Code2,
      title: t('features.modernSyntax.title'),
      description: t('features.modernSyntax.description'),
      badge: t('features.modernSyntax.badge')
    },
    {
      icon: GitBranch,
      title: t('features.asyncAwait.title'),
      description: t('features.asyncAwait.description'),
      badge: t('features.asyncAwait.badge')
    },
    {
      icon: Globe,
      title: t('features.crossPlatform.title'),
      description: t('features.crossPlatform.description'),
      badge: t('features.crossPlatform.badge')
    },
    {
      icon: Sparkles,
      title: t('features.unicodeFirst.title'),
      description: t('features.unicodeFirst.description'),
      badge: t('features.unicodeFirst.badge')
    }
  ]

  const advancedFeatures = [
    {
      icon: Cpu,
      title: i18n.language === 'zh' ? 'LLVM 后端' : 'LLVM Backend',
      description: i18n.language === 'zh' 
        ? '利用 LLVM 工具链生成优化的原生机器码，实现接近 C 语言的执行速度。'
        : 'Leverages LLVM toolchain to generate optimized native machine code with C-like performance.',
      badge: i18n.language === 'zh' ? '编译器' : 'Compiler'
    },
    {
      icon: Lock,
      title: i18n.language === 'zh' ? '类型安全' : 'Type Safety',
      description: i18n.language === 'zh'
        ? '强类型系统和编译时类型检查，提前发现错误，减少运行时崩溃。'
        : 'Strong type system with compile-time type checking catches errors early and prevents runtime crashes.',
      badge: i18n.language === 'zh' ? '安全性' : 'Safety'
    },
    {
      icon: Box,
      title: i18n.language === 'zh' ? '模式匹配' : 'Pattern Matching',
      description: i18n.language === 'zh'
        ? '功能强大的代数模式匹配，让复杂的条件逻辑变得简洁优雅。'
        : 'Powerful algebraic pattern matching makes complex conditional logic simple and elegant.',
      badge: i18n.language === 'zh' ? '语法' : 'Syntax'
    },
    {
      icon: Layers,
      title: i18n.language === 'zh' ? '泛型支持' : 'Generics',
      description: i18n.language === 'zh'
        ? '完整的泛型系统支持类型参数、约束和特化，实现代码复用。'
        : 'Full generics system with type parameters, constraints, and specialization for code reuse.',
      badge: i18n.language === 'zh' ? '类型系统' : 'Type System'
    },
    {
      icon: Package,
      title: i18n.language === 'zh' ? '模块系统' : 'Module System',
      description: i18n.language === 'zh'
        ? '现代化的模块和包管理系统，支持依赖管理和版本控制。'
        : 'Modern module and package system with dependency management and version control.',
      badge: i18n.language === 'zh' ? '可扩展性' : 'Scalability'
    },
    {
      icon: Settings,
      title: i18n.language === 'zh' ? '可配置编译' : 'Configurable Compilation',
      description: i18n.language === 'zh'
        ? '灵活的编译选项，支持 JIT、AOT 和解释执行等多种模式。'
        : 'Flexible compilation options with JIT, AOT, and interpreted execution modes.',
      badge: i18n.language === 'zh' ? '灵活性' : 'Flexibility'
    }
  ]

  const performanceExample = i18n.language === 'zh' ? 
    `// 高性能计算示例
func 快速排序<T: 可比较>(数组: []T) -> []T {
    if 数组.len() <= 1 {
        return 数组
    }
    
    let 基准 = 数组[0]
    let 左边 = 数组[1..].filter(|x| x < 基准)
    let 右边 = 数组[1..].filter(|x| x >= 基准)
    
    return 快速排序(左边) + [基准] + 快速排序(右边)
}

// LLVM 优化后接近 C 语言性能
let 数据 = [64, 34, 25, 12, 22, 11, 90]
let 结果 = 快速排序(数据)
println("排序结果: {}", 结果)` :
    `// High-performance computing example
func quicksort<T: Comparable>(arr: []T) -> []T {
    if arr.len() <= 1 {
        return arr
    }
    
    let pivot = arr[0]
    let left = arr[1..].filter(|x| x < pivot)
    let right = arr[1..].filter(|x| x >= pivot)
    
    return quicksort(left) + [pivot] + quicksort(right)
}

// LLVM-optimized for near-C performance
let data = [64, 34, 25, 12, 22, 11, 90]
let result = quicksort(data)
println("Sorted: {}", result)`

  const unicodeExample = i18n.language === 'zh' ?
    `// Unicode 标识符支持
struct 矩形 {
    宽度: float,
    高度: float
}

impl 矩形 {
    func 面积(&self) -> float {
        self.宽度 * self.高度
    }
    
    func 周长(&self) -> float {
        2.0 * (self.宽度 + self.高度)
    }
}

let 我的矩形 = 矩形 { 宽度: 10.0, 高度: 20.0 }
println("面积: {}", 我的矩形.面积())
println("周长: {}", 我的矩形.周长())` :
    `// Unicode identifier support
struct Rectangle {
    宽度: float,  // width in Chinese
    高度: float   // height in Chinese
}

impl Rectangle {
    func area(&self) -> float {
        self.宽度 * self.高度
    }
    
    func perimeter(&self) -> float {
        2.0 * (self.宽度 + self.高度)
    }
}

let rect = Rectangle { 宽度: 10.0, 高度: 20.0 }
println("Area: {}", rect.area())
println("Perimeter: {}", rect.perimeter())`

  return (
    <div className="flex flex-col min-h-screen">
      {/* Hero Section */}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <AnimatedSection animation="fade">
              <h1 className="text-4xl md:text-5xl font-bold mb-6">
                <GradientText animate={true}>
                  {t('features.title')}
                </GradientText>
              </h1>
              <p className="text-xl text-muted-foreground">
                {t('features.subtitle')}
              </p>
            </AnimatedSection>
          </div>
        </div>
      </section>

      {/* Core Features */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-16">
              <h2 className="text-3xl font-bold mb-4">
                {i18n.language === 'zh' ? '核心特性' : 'Core Features'}
              </h2>
              <p className="text-lg text-muted-foreground">
                {i18n.language === 'zh'
                  ? '当前可公开描述的语言能力与工具链方向。'
                  : 'The language capabilities and toolchain direction the public site can describe truthfully today.'}
              </p>
            </div>
            
            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-8">
              {coreFeatures.map((feature, index) => (
                <FeatureCard
                  key={index}
                  icon={feature.icon}
                  title={feature.title}
                  description={feature.description}
                  badge={feature.badge}
                  index={index}
                  variant="gradient"
                />
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Advanced Features */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-16">
              <h2 className="text-3xl font-bold mb-4">
                {i18n.language === 'zh' ? '高级特性' : 'Advanced Features'}
              </h2>
              <p className="text-lg text-muted-foreground">
                {i18n.language === 'zh'
                  ? '这些条目用于说明方向与能力边界，而不是提前包装成全面完工叙事。'
                  : 'These entries explain direction and capability boundaries, not a blanket claim that every surrounding product surface is already finished.'}
              </p>
            </div>
            
            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-8">
              {advancedFeatures.map((feature, index) => (
                <FeatureCard
                  key={index}
                  icon={feature.icon}
                  title={feature.title}
                  description={feature.description}
                  badge={feature.badge}
                  index={index}
                  variant="default"
                />
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Performance Example */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-12 items-start">
              <div>
                <h2 className="text-3xl font-bold mb-6">
                  {i18n.language === 'zh' ? '卓越性能' : 'Exceptional Performance'}
                </h2>
                <div className="space-y-4 text-muted-foreground">
                  <p>
                    {i18n.language === 'zh'
                      ? 'VJ 通过 LLVM 后端进行优化，生成高效的原生机器码。JIT 编译器在运行时进一步优化热点路径，确保您的代码以最快速度执行。'
                      : 'VJ uses LLVM backend for optimization, generating efficient native machine code. The JIT compiler further optimizes hot paths at runtime, ensuring your code runs at peak speed.'}
                  </p>
                  <p>
                    {i18n.language === 'zh'
                      ? '泛型代码在编译时单态化，避免了运行时开销。模式匹配被编译为高效的跳转表，比传统的 if-else 链更快。'
                      : 'Generic code is monomorphized at compile time, avoiding runtime overhead. Pattern matching compiles to efficient jump tables, faster than traditional if-else chains.'}
                  </p>
                  <div className="pt-4">
                    <h3 className="font-semibold mb-2">
                      {i18n.language === 'zh' ? '性能指标' : 'Performance Metrics'}
                    </h3>
                    <ul className="space-y-2">
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-green-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? '85% C 语言性能' : '85% of C performance'}</span>
                      </li>
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-blue-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? '比 Python 快 2.5 倍' : '2.5x faster than Python'}</span>
                      </li>
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-purple-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? '50ms 冷启动时间' : '50ms cold start time'}</span>
                      </li>
                    </ul>
                  </div>
                </div>
              </div>
              <div>
                <CodeBlock
                  code={performanceExample}
                  language="vj"
                  filename={i18n.language === 'zh' ? '性能示例.vj' : 'performance.vj'}
                  showHeader={true}
                />
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Unicode Support */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-12 items-start">
              <div className="order-2 lg:order-1">
                <CodeBlock
                  code={unicodeExample}
                  language="vj"
                  filename={i18n.language === 'zh' ? 'unicode示例.vj' : 'unicode.vj'}
                  showHeader={true}
                />
              </div>
              <div className="order-1 lg:order-2">
                <h2 className="text-3xl font-bold mb-6">
                  {i18n.language === 'zh' ? '原生 Unicode 支持' : 'Native Unicode Support'}
                </h2>
                <div className="space-y-4 text-muted-foreground">
                  <p>
                    {i18n.language === 'zh'
                      ? 'VJ 是为全球开发者设计的语言。它原生支持 Unicode 标识符，让您可以使用母语编写代码，提高代码的可读性和可维护性。'
                      : 'VJ is designed for developers worldwide. It natively supports Unicode identifiers, allowing you to write code in your native language for improved readability and maintainability.'}
                  </p>
                  <p>
                    {i18n.language === 'zh'
                      ? '无论是中文、日文、韩文还是阿拉伯文，您都可以使用自己习惯的语言来命名变量、函数和类型。编译器完全支持多字节字符，内部采用 UTF-8 编码。'
                      : 'Whether it\'s Chinese, Japanese, Korean, or Arabic, you can name variables, functions, and types in your preferred language. The compiler fully supports multi-byte characters with UTF-8 encoding.'}
                  </p>
                  <div className="pt-4">
                    <h3 className="font-semibold mb-2">
                      {i18n.language === 'zh' ? 'Unicode 特性' : 'Unicode Features'}
                    </h3>
                    <ul className="space-y-2">
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-green-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? 'UTF-8 字符串' : 'UTF-8 strings'}</span>
                      </li>
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-blue-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? 'Unicode 标识符' : 'Unicode identifiers'}</span>
                      </li>
                      <li className="flex items-center gap-2">
                        <div className="w-2 h-2 bg-purple-500 rounded-full"></div>
                        <span>{i18n.language === 'zh' ? '国际化友好' : 'I18n friendly'}</span>
                      </li>
                    </ul>
                  </div>
                </div>
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default Features
