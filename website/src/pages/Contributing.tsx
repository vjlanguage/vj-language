import ExternalEntry from '../components/ExternalEntry'
import React from 'react'
import { useTranslation } from 'react-i18next'
import { Heart, Code2, GitPullRequest, Bug, BookOpen, Users, MessageSquare } from 'lucide-react'
import AnimatedSection from '../components/AnimatedSection'
import CodeBlock from '../components/CodeBlock'
import GradientText from '../components/GradientText'
import { Card, CardContent, CardHeader, CardTitle } from '../components/ui/card'
import { Button } from '../components/ui/button'

const Contributing: React.FC = () => {
  const { i18n } = useTranslation()

  const ways = [
    {
      icon: Code2,
      title: i18n.language === 'zh' ? '贡献代码' : 'Code Contributions',
      description: i18n.language === 'zh'
        ? '提交新功能、修复 bug 或改进现有代码'
        : 'Submit new features, fix bugs, or improve existing code'
    },
    {
      icon: Bug,
      title: i18n.language === 'zh' ? '报告问题' : 'Report Issues',
      description: i18n.language === 'zh'
        ? '帮助我们发现和修复 bug'
        : 'Help us find and fix bugs'
    },
    {
      icon: BookOpen,
      title: i18n.language === 'zh' ? '改进文档' : 'Improve Documentation',
      description: i18n.language === 'zh'
        ? '完善文档、修正错别字、添加示例'
        : 'Enhance docs, fix typos, add examples'
    },
    {
      icon: MessageSquare,
      title: i18n.language === 'zh' ? '参与讨论' : 'Join Discussions',
      description: i18n.language === 'zh'
        ? '在社区中分享想法和反馈'
        : 'Share ideas and feedback in the community'
    },
    {
      icon: GitPullRequest,
      title: i18n.language === 'zh' ? '审查 PR' : 'Review PRs',
      description: i18n.language === 'zh'
        ? '审查其他人的 Pull Request'
        : 'Review pull requests from others'
    },
    {
      icon: Users,
      title: i18n.language === 'zh' ? '帮助他人' : 'Help Others',
      description: i18n.language === 'zh'
        ? '在论坛和聊天中回答问题'
        : 'Answer questions in forums and chat'
    }
  ]

  const setupCode = i18n.language === 'zh' ?
    `# 1. Fork 并克隆仓库
git clone https://github.com/YOUR_USERNAME/vj.git
cd vj

# 2. 添加上游仓库
git remote add upstream https://github.com/vjlanguage/vj.git

# 3. 安装依赖
make deps

# 4. 构建项目
make build

# 5. 运行测试
make test` :
    `# 1. Fork and clone the repository
git clone https://github.com/YOUR_USERNAME/vj.git
cd vj

# 2. Add upstream remote
git remote add upstream https://github.com/vjlanguage/vj.git

# 3. Install dependencies
make deps

# 4. Build the project
make build

# 5. Run tests
make test`

  const prCode = i18n.language === 'zh' ?
    `# 1. 创建新分支
git checkout -b feature/我的新功能

# 2. 进行修改并提交
git add .
git commit -m "添加新功能: 描述"

# 3. 推送到你的 fork
git push origin feature/我的新功能

# 4. 在 GitHub 上创建 Pull Request` :
    `# 1. Create a new branch
git checkout -b feature/my-new-feature

# 2. Make changes and commit
git add .
git commit -m "Add feature: description"

# 3. Push to your fork
git push origin feature/my-new-feature

# 4. Create Pull Request on GitHub`

  const guidelines = [
    {
      title: i18n.language === 'zh' ? '代码风格' : 'Code Style',
      items: i18n.language === 'zh'
        ? [
            '遵循项目现有的代码风格',
            '运行 make lint 检查代码',
            '使用有意义的变量和函数名',
            '添加必要的注释'
          ]
        : [
            'Follow existing code style',
            'Run make lint to check code',
            'Use meaningful variable and function names',
            'Add necessary comments'
          ]
    },
    {
      title: i18n.language === 'zh' ? '测试' : 'Testing',
      items: i18n.language === 'zh'
        ? [
            '为新功能添加测试',
            '确保所有测试通过',
            '测试覆盖边界情况',
            '运行 make test 验证'
          ]
        : [
            'Add tests for new features',
            'Ensure all tests pass',
            'Test edge cases',
            'Run make test to verify'
          ]
    },
    {
      title: i18n.language === 'zh' ? '提交信息' : 'Commit Messages',
      items: i18n.language === 'zh'
        ? [
            '使用清晰的提交信息',
            '第一行不超过 50 字符',
            '用现在时态描述改动',
            '引用相关的 issue 编号'
          ]
        : [
            'Write clear commit messages',
            'Keep first line under 50 chars',
            'Use present tense',
            'Reference issue numbers'
          ]
    },
    {
      title: i18n.language === 'zh' ? '文档' : 'Documentation',
      items: i18n.language === 'zh'
        ? [
            '更新相关文档',
            '添加 API 文档注释',
            '提供使用示例',
            '更新 CHANGELOG.md'
          ]
        : [
            'Update relevant docs',
            'Add API doc comments',
            'Provide usage examples',
            'Update CHANGELOG.md'
          ]
    }
  ]

  return (
    <div className="flex flex-col min-h-screen">
      {/* Hero Section */}
      <section className="relative py-20 bg-gradient-to-br from-background via-background to-vj-blue-50/20 dark:to-vj-blue-950/20">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <AnimatedSection animation="fade">
              <div className="inline-flex items-center justify-center p-3 bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 rounded-full mb-6">
                <Heart className="w-8 h-8 text-vj-blue-500" />
              </div>
              <h1 className="text-4xl md:text-5xl font-bold mb-6">
                <GradientText animate={true}>
                  {i18n.language === 'zh' ? '贡献指南' : 'Contributing Guide'}
                </GradientText>
              </h1>
              <p className="text-xl text-muted-foreground">
                {i18n.language === 'zh'
                  ? '欢迎加入 VJ 语言社区！你的贡献让 VJ 变得更好'
                  : 'Welcome to the VJ community! Your contributions make VJ better'}
              </p>
            </AnimatedSection>
          </div>
        </div>
      </section>

      {/* Ways to Contribute */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {i18n.language === 'zh' ? '贡献方式' : 'Ways to Contribute'}
              </h2>
              <p className="text-lg text-muted-foreground">
                {i18n.language === 'zh'
                  ? '无论你的技能水平如何，都有适合你的贡献方式'
                  : 'There are many ways to contribute, regardless of your skill level'}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-6">
              {ways.map((way, index) => (
                <Card key={index} className="hover:shadow-lg transition-shadow">
                  <CardHeader>
                    <div className="p-3 bg-gradient-to-br from-vj-blue-500/10 to-vj-purple-500/10 rounded-lg w-fit mb-3">
                      <way.icon className="w-6 h-6 text-vj-blue-500" />
                    </div>
                    <CardTitle className="text-lg">{way.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <p className="text-sm text-muted-foreground">{way.description}</p>
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Getting Started */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {i18n.language === 'zh' ? '开始贡献' : 'Getting Started'}
              </h2>
              <p className="text-lg text-muted-foreground">
                {i18n.language === 'zh'
                  ? '设置开发环境并开始你的第一个贡献'
                  : 'Set up your development environment and make your first contribution'}
              </p>
            </div>

            <div className="space-y-8">
              <Card>
                <CardHeader>
                  <CardTitle>
                    {i18n.language === 'zh' ? '1. 设置开发环境' : '1. Development Setup'}
                  </CardTitle>
                </CardHeader>
                <CardContent>
                  <CodeBlock
                    code={setupCode}
                    language="bash"
                    showHeader={false}
                  />
                </CardContent>
              </Card>

              <Card>
                <CardHeader>
                  <CardTitle>
                    {i18n.language === 'zh' ? '2. 创建 Pull Request' : '2. Creating a Pull Request'}
                  </CardTitle>
                </CardHeader>
                <CardContent>
                  <CodeBlock
                    code={prCode}
                    language="bash"
                    showHeader={false}
                  />
                </CardContent>
              </Card>
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Guidelines */}
      <AnimatedSection animation="slideUp" className="py-20">
        <div className="container mx-auto px-4">
          <div className="max-w-6xl mx-auto">
            <div className="text-center mb-12">
              <h2 className="text-3xl font-bold mb-4">
                {i18n.language === 'zh' ? '贡献指南' : 'Contribution Guidelines'}
              </h2>
              <p className="text-lg text-muted-foreground">
                {i18n.language === 'zh'
                  ? '遵循这些指南以确保顺利的贡献流程'
                  : 'Follow these guidelines to ensure a smooth contribution process'}
              </p>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
              {guidelines.map((guideline, index) => (
                <Card key={index}>
                  <CardHeader>
                    <CardTitle className="text-xl">{guideline.title}</CardTitle>
                  </CardHeader>
                  <CardContent>
                    <ul className="space-y-2">
                      {guideline.items.map((item, idx) => (
                        <li key={idx} className="flex items-start gap-2">
                          <div className="w-1.5 h-1.5 bg-vj-blue-500 rounded-full mt-2 shrink-0"></div>
                          <span className="text-sm text-muted-foreground">{item}</span>
                        </li>
                      ))}
                    </ul>
                  </CardContent>
                </Card>
              ))}
            </div>
          </div>
        </div>
      </AnimatedSection>

      {/* Code of Conduct */}
      <AnimatedSection animation="slideUp" className="py-20 bg-muted/30">
        <div className="container mx-auto px-4">
          <div className="max-w-4xl mx-auto text-center">
            <h2 className="text-3xl font-bold mb-6">
              {i18n.language === 'zh' ? '行为准则' : 'Code of Conduct'}
            </h2>
            <div className="text-muted-foreground space-y-4 text-left">
              <p>
                {i18n.language === 'zh'
                  ? 'VJ 社区致力于为每个人提供友好、安全和包容的环境。我们期望所有参与者：'
                  : 'The VJ community is committed to providing a friendly, safe, and welcoming environment for all. We expect all participants to:'}
              </p>
              <ul className="list-disc list-inside space-y-2 ml-4">
                <li>
                  {i18n.language === 'zh'
                    ? '尊重不同观点和经验'
                    : 'Be respectful of differing viewpoints and experiences'}
                </li>
                <li>
                  {i18n.language === 'zh'
                    ? '优雅地接受建设性批评'
                    : 'Gracefully accept constructive criticism'}
                </li>
                <li>
                  {i18n.language === 'zh'
                    ? '关注对社区最有利的事情'
                    : 'Focus on what is best for the community'}
                </li>
                <li>
                  {i18n.language === 'zh'
                    ? '对其他社区成员表现同理心'
                    : 'Show empathy towards other community members'}
                </li>
              </ul>
            </div>

            <div className="mt-8 flex flex-col sm:flex-row gap-4 justify-center">
              <Button variant="gradient" size="lg" asChild>
                <ExternalEntry href="https://github.com/vjlanguage/vj" target="_blank" rel="noopener noreferrer">
                  {i18n.language === 'zh' ? '访问 GitHub' : 'Visit GitHub'}
                </ExternalEntry>
              </Button>
              <Button variant="outline" size="lg" asChild>
                <ExternalEntry href="https://discord.gg/vj-lang" target="_blank" rel="noopener noreferrer">
                  {i18n.language === 'zh' ? '加入 Discord' : 'Join Discord'}
                </ExternalEntry>
              </Button>
            </div>
          </div>
        </div>
      </AnimatedSection>
    </div>
  )
}

export default Contributing
