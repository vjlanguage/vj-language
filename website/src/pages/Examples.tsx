import React, { useState } from 'react'
import { useTranslation } from 'react-i18next'
import { 
  Code2, 
  Sparkles, 
  Network, 
  Database,
  GitBranch,
  Layers
} from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from '../components/ui/card'
import { Badge } from '../components/ui/badge'

interface Example {
  id: string
  icon: React.ElementType
  title: string
  titleZh: string
  description: string
  descriptionZh: string
  category: string
  categoryZh: string
  code: string
  codeZh: string
}

const Examples: React.FC = () => {
  const { i18n } = useTranslation()
  const [selectedExample, setSelectedExample] = useState<string>('fibonacci')

  const examples: Example[] = [
    {
      id: 'fibonacci',
      icon: Code2,
      title: 'Fibonacci Sequence',
      titleZh: '斐波那契数列',
      description: 'Classic recursive algorithm with pattern matching',
      descriptionZh: '使用模式匹配的经典递归算法',
      category: 'Algorithms',
      categoryZh: '算法',
      code: `// Fibonacci with pattern matching
func fibonacci(n: int) -> int {
    match n {
        0 => 0,
        1 => 1,
        _ => fibonacci(n - 1) + fibonacci(n - 2)
    }
}

// Optimized iterative version
func fib_fast(n: int) -> int {
    if n <= 1 {
        return n
    }
    
    let mut a = 0
    let mut b = 1
    
    for _ in 2..=n {
        let temp = a + b
        a = b
        b = temp
    }
    
    return b
}

func main() {
    println("Fibonacci(10) = {}", fibonacci(10))
    println("Fast Fib(100) = {}", fib_fast(100))
}`,
      codeZh: `// 使用模式匹配的斐波那契
func 斐波那契(n: int) -> int {
    match n {
        0 => 0,
        1 => 1,
        _ => 斐波那契(n - 1) + 斐波那契(n - 2)
    }
}

// 优化的迭代版本
func 快速斐波那契(n: int) -> int {
    if n <= 1 {
        return n
    }
    
    let mut a = 0
    let mut b = 1
    
    for _ in 2..=n {
        let temp = a + b
        a = b
        b = temp
    }
    
    return b
}

func main() {
    println("斐波那契(10) = {}", 斐波那契(10))
    println("快速斐波那契(100) = {}", 快速斐波那契(100))
}`
    },
    {
      id: 'object-json',
      icon: Network,
      title: 'Open Objects & JsonValue',
      titleZh: '开放对象与 JsonValue',
      description: 'JSON-shaped bags stay dynamic; concrete scalars need as T',
      descriptionZh: 'JSON 形袋保持动态；落到具体标量需 as T',
      category: 'Types',
      categoryZh: '类型',
      code: `import jsonValue from "std/jsonValue"

func scoreOf(bag: object) -> int {
    return (bag.score as int) ?? 0
}

func main() {
    let bag: object = {"name": "vj", "score": 42}
    let wire: jsonValue.JsonValueOrNull = bag
    println("score={}", scoreOf(bag))
    println("wire ok={}", wire != null)
}`,
      codeZh: `import jsonValue from "std/jsonValue"

func 取分数(袋: object) -> int {
    return (袋.score as int) ?? 0
}

func main() {
    let 袋: object = {"姓名": "问剑", "score": 42}
    let 线: jsonValue.JsonValueOrNull = 袋
    println("分数={}", 取分数(袋))
    println("线值有效={}", 线 != null)
}`
    },
    {
      id: 'generics',
      icon: Layers,
      title: 'Generic Data Structures',
      titleZh: '泛型数据结构',
      description: 'Type-safe generic collections with constraints',
      descriptionZh: '类型安全的泛型集合与约束',
      category: 'Generics',
      categoryZh: '泛型',
      code: `// Generic Stack implementation
struct Stack<T> {
    items: []T
}

impl<T> Stack<T> {
    func new() -> Stack<T> {
        Stack { items: [] }
    }
    
    func push(&mut self, item: T) {
        self.items.push(item)
    }
    
    func pop(&mut self) -> Option<T> {
        self.items.pop()
    }
    
    func peek(&self) -> Option<&T> {
        self.items.last()
    }
    
    func is_empty(&self) -> bool {
        self.items.is_empty()
    }
}

// Generic function with trait bounds
func find_max<T: Comparable>(arr: []T) -> Option<T> {
    if arr.is_empty() {
        return None
    }
    
    let mut max = arr[0]
    for item in arr[1..] {
        if item > max {
            max = item
        }
    }
    Some(max)
}

func main() {
    let mut stack = Stack::new()
    stack.push(1)
    stack.push(2)
    stack.push(3)
    
    println("Pop: {:?}", stack.pop())
    
    let numbers = [3, 7, 2, 9, 1]
    println("Max: {:?}", find_max(numbers))
}`,
      codeZh: `// 泛型栈实现
struct 栈<T> {
    元素: []T
}

impl<T> 栈<T> {
    func 新建() -> 栈<T> {
        栈 { 元素: [] }
    }
    
    func 压入(&mut self, 元素: T) {
        self.元素.push(元素)
    }
    
    func 弹出(&mut self) -> Option<T> {
        self.元素.pop()
    }
    
    func 查看(&self) -> Option<&T> {
        self.元素.last()
    }
    
    func 是否为空(&self) -> bool {
        self.元素.is_empty()
    }
}

// 带有特征约束的泛型函数
func 查找最大值<T: Comparable>(数组: []T) -> Option<T> {
    if 数组.is_empty() {
        return None
    }
    
    let mut 最大值 = 数组[0]
    for 元素 in 数组[1..] {
        if 元素 > 最大值 {
            最大值 = 元素
        }
    }
    Some(最大值)
}

func main() {
    let mut 我的栈 = 栈::新建()
    我的栈.压入(1)
    我的栈.压入(2)
    我的栈.压入(3)
    
    println("弹出: {:?}", 我的栈.弹出())
    
    let 数字 = [3, 7, 2, 9, 1]
    println("最大值: {:?}", 查找最大值(数字))
}`
    },
    {
      id: 'structs',
      icon: Database,
      title: 'Structs and Methods',
      titleZh: '结构体和方法',
      description: 'Object-oriented programming with structs',
      descriptionZh: '使用结构体的面向对象编程',
      category: 'OOP',
      categoryZh: '面向对象',
      code: `// Define a struct
struct Person {
    name: string,
    age: int,
    email: string
}

impl Person {
    // Constructor
    func new(name: string, age: int) -> Person {
        Person {
            name,
            age,
            email: ""
        }
    }
    
    // Method
    func greet(&self) {
        println("Hello, I'm {} and I'm {} years old", 
                self.name, self.age)
    }
    
    // Mutable method
    func set_email(&mut self, email: string) {
        self.email = email
    }
    
    // Static method
    func from_name(name: string) -> Person {
        Person::new(name, 0)
    }
}

func main() {
    let mut person = Person::new("Alice", 30)
    person.greet()
    
    person.set_email("alice@example.com")
    println("Email: {}", person.email)
    
    let another = Person::from_name("Bob")
    another.greet()
}`,
      codeZh: `// 定义结构体
struct 人 {
    姓名: string,
    年龄: int,
    邮箱: string
}

impl 人 {
    // 构造函数
    func 新建(姓名: string, 年龄: int) -> 人 {
        人 {
            姓名,
            年龄,
            邮箱: ""
        }
    }
    
    // 方法
    func 问候(&self) {
        println("你好，我是{}，今年{}岁", 
                self.姓名, self.年龄)
    }
    
    // 可变方法
    func 设置邮箱(&mut self, 邮箱: string) {
        self.邮箱 = 邮箱
    }
    
    // 静态方法
    func 从姓名创建(姓名: string) -> 人 {
        人::新建(姓名, 0)
    }
}

func main() {
    let mut 某人 = 人::新建("小明", 30)
    某人.问候()
    
    某人.设置邮箱("xiaoming@example.com")
    println("邮箱: {}", 某人.邮箱)
    
    let 另一个人 = 人::从姓名创建("小红")
    另一个人.问候()
}`
    },
    {
      id: 'pattern',
      icon: GitBranch,
      title: 'Pattern Matching',
      titleZh: '模式匹配',
      description: 'Advanced pattern matching with guards',
      descriptionZh: '带守卫的高级模式匹配',
      category: 'Control Flow',
      categoryZh: '控制流',
      code: `// Enum for different shapes
enum Shape {
    Circle(radius: float),
    Rectangle(width: float, height: float),
    Triangle(a: float, b: float, c: float)
}

impl Shape {
    func area(&self) -> float {
        match self {
            Circle(r) => 3.14159 * r * r,
            Rectangle(w, h) => w * h,
            Triangle(a, b, c) => {
                // Heron's formula
                let s = (a + b + c) / 2.0
                (s * (s - a) * (s - b) * (s - c)).sqrt()
            }
        }
    }
}

// Pattern matching with guards
func classify_number(n: int) -> string {
    match n {
        0 => "zero",
        n if n < 0 => "negative",
        n if n % 2 == 0 => "positive even",
        n if n % 2 == 1 => "positive odd",
        _ => "unknown"
    }
}

// Destructuring patterns
func process_point(point: (int, int)) {
    match point {
        (0, 0) => println("Origin"),
        (x, 0) => println("On x-axis at {}", x),
        (0, y) => println("On y-axis at {}", y),
        (x, y) if x == y => println("On diagonal at ({}, {})", x, y),
        (x, y) => println("Point at ({}, {})", x, y)
    }
}

func main() {
    let circle = Shape::Circle(5.0)
    println("Circle area: {}", circle.area())
    
    println("{} is {}", 42, classify_number(42))
    
    process_point((3, 3))
}`,
      codeZh: `// 不同形状的枚举
enum 形状 {
    圆形(半径: float),
    矩形(宽: float, 高: float),
    三角形(a: float, b: float, c: float)
}

impl 形状 {
    func 面积(&self) -> float {
        match self {
            圆形(r) => 3.14159 * r * r,
            矩形(w, h) => w * h,
            三角形(a, b, c) => {
                // 海伦公式
                let s = (a + b + c) / 2.0
                (s * (s - a) * (s - b) * (s - c)).sqrt()
            }
        }
    }
}

// 带守卫的模式匹配
func 分类数字(n: int) -> string {
    match n {
        0 => "零",
        n if n < 0 => "负数",
        n if n % 2 == 0 => "正偶数",
        n if n % 2 == 1 => "正奇数",
        _ => "未知"
    }
}

// 解构模式
func 处理点(点: (int, int)) {
    match 点 {
        (0, 0) => println("原点"),
        (x, 0) => println("在x轴上，位置{}", x),
        (0, y) => println("在y轴上，位置{}", y),
        (x, y) if x == y => println("在对角线上({}, {})", x, y),
        (x, y) => println("点在({}, {})", x, y)
    }
}

func main() {
    let 圆 = 形状::圆形(5.0)
    println("圆的面积: {}", 圆.面积())
    
    println("{} 是 {}", 42, 分类数字(42))
    
    处理点((3, 3))
}`
    },
    {
      id: 'error',
      icon: Sparkles,
      title: 'Error Handling',
      titleZh: '错误处理',
      description: 'throw/catch and module-local error enums',
      descriptionZh: 'throw/catch 与模块内错误枚举',
      category: 'Error Handling',
      categoryZh: '错误处理',
      code: `// Custom error type (module-local enum — not language Result<T,E>)
enum FileError {
    NotFound(path: string),
    PermissionDenied(path: string),
    IOError(message: string)
}

func readFile(path: string) -> string {
    if !fileExists(path) {
        throw FileError::NotFound(path)
    }
    if !hasPermission(path) {
        throw FileError::PermissionDenied(path)
    }
    return tryRead(path)
}

func main() {
    try {
        let content = readFile("config.txt")
        println("bytes={}", content.len())
    } catch e {
        match e {
            FileError::NotFound(path) => println("missing: {}", path),
            FileError::PermissionDenied(path) => println("denied: {}", path),
            FileError::IOError(msg) => println("io: {}", msg),
            _ => println("other error")
        }
    }
}`,
      codeZh: `// 自定义错误类型（模块内枚举 — 不是语言级 Result<T,E>）
enum 文件错误 {
    未找到(路径: string),
    权限被拒(路径: string),
    IO错误(消息: string)
}

func 读取文件(路径: string) -> string {
    if !文件存在(路径) {
        throw 文件错误::未找到(路径)
    }
    if !有权限(路径) {
        throw 文件错误::权限被拒(路径)
    }
    return 尝试读取(路径)
}

func main() {
    try {
        let 内容 = 读取文件("config.txt")
        println("字节={}", 内容.len())
    } catch e {
        match e {
            文件错误::未找到(路径) => println("缺失: {}", 路径),
            文件错误::权限被拒(路径) => println("拒绝: {}", 路径),
            文件错误::IO错误(消息) => println("IO: {}", 消息),
            _ => println("其他错误")
        }
    }
}`
    }
  ]

  const currentExample = examples.find(ex => ex.id === selectedExample) || examples[0]

  return (
    <div className="flex flex-col min-h-screen">
      {/* Hero Section */}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <AnimatedSection animation="fade">
              <h1 className="text-4xl md:text-5xl font-bold mb-6">
                <GradientText animate={true}>
                  {i18n.language === 'zh' ? '代码示例' : 'Code Examples'}
                </GradientText>
              </h1>
              <p className="text-xl text-muted-foreground">
                {i18n.language === 'zh'
                  ? '通过实际例子学习问剑语言的特性'
                  : 'Learn VJ features through practical examples'}
              </p>
            </AnimatedSection>
          </div>
        </div>
      </section>

      {/* Examples Grid */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-7xl mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-3 gap-8">
              {/* Sidebar */}
              <div className="lg:col-span-1 space-y-4">
                <h2 className="text-2xl font-bold mb-6">
                  {i18n.language === 'zh' ? '选择示例' : 'Choose Example'}
                </h2>
                <div className="space-y-2">
                  {examples.map((example) => (
                    <Card
                      key={example.id}
                      className={`cursor-pointer transition-all hover:shadow-lg ${
                        selectedExample === example.id 
                          ? 'ring-2 ring-vj-blue-500 dark:ring-vj-blue-400' 
                          : ''
                      }`}
                      onClick={() => setSelectedExample(example.id)}
                    >
                      <CardHeader className="p-4">
                        <div className="flex items-start gap-3">
                          <div className="p-2 rounded-lg bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10">
                            <example.icon className="w-5 h-5 text-vj-blue-500" />
                          </div>
                          <div className="flex-1 min-w-0">
                            <CardTitle className="text-base mb-1">
                              {i18n.language === 'zh' ? example.titleZh : example.title}
                            </CardTitle>
                            <CardDescription className="text-xs">
                              {i18n.language === 'zh' ? example.descriptionZh : example.description}
                            </CardDescription>
                            <Badge variant="secondary" className="mt-2 text-xs">
                              {i18n.language === 'zh' ? example.categoryZh : example.category}
                            </Badge>
                          </div>
                        </div>
                      </CardHeader>
                    </Card>
                  ))}
                </div>
              </div>

              {/* Code Display */}
              <div className="lg:col-span-2">
                <Card className="h-full">
                  <CardHeader>
                    <div className="flex items-start justify-between">
                      <div>
                        <CardTitle className="text-2xl mb-2">
                          {i18n.language === 'zh' ? currentExample.titleZh : currentExample.title}
                        </CardTitle>
                        <CardDescription>
                          {i18n.language === 'zh' ? currentExample.descriptionZh : currentExample.description}
                        </CardDescription>
                      </div>
                      <Badge variant="vj">
                        {i18n.language === 'zh' ? currentExample.categoryZh : currentExample.category}
                      </Badge>
                    </div>
                  </CardHeader>
                  <CardContent>
                    <CodeBlock
                      code={i18n.language === 'zh' ? currentExample.codeZh : currentExample.code}
                      language="vj"
                      filename={`${currentExample.id}.vj`}
                      showHeader={true}
                    />
                  </CardContent>
                </Card>
              </div>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default Examples
