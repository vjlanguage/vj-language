import { z } from 'zod'

export const collectionSchema = z.enum(['posts'])
export type Collection = z.infer<typeof collectionSchema>

export const collections = {
  posts: {
    label: 'Blog posts',
    singular: 'post',
    description: 'Write and publish articles for the VJ Language blog.',
  },
} as const

export const statusSchema = z.enum(['draft', 'published'])
export type Status = z.infer<typeof statusSchema>

function within(limit: number) {
  return (value: string) => Array.from(value).length <= limit
}

export const postSummarySchema = z.object({
  title: z.string(),
  slug: z.string(),
  summary: z.string(),
  status: statusSchema,
  id: z.string(),
  createdAt: z.iso.datetime(),
  updatedAt: z.iso.datetime(),
  publishedAt: z.iso.datetime().nullable(),
})

export const postSchema = postSummarySchema.extend({ body: z.string() })
export type Entry = z.infer<typeof postSchema>

export const emptyContent = {
  slug: '',
  title: '',
  summary: '',
  body: '',
  status: 'draft' as Status,
}

export type ContentValues = typeof emptyContent

export function editorSchema() {
  return z.object({
    title: z.string().trim().min(1, 'Enter a title.').refine(within(160), 'Use up to 160 characters.'),
    slug: z.string().trim().max(100).regex(/^[a-z0-9]+(?:-[a-z0-9]+)*$/, 'Use lowercase letters, numbers, and single hyphens.'),
    summary: z.string().trim().refine(within(500), 'Use up to 500 characters.'),
    body: z.string().refine((value) => value.trim().length > 0, 'Enter the body.').refine(within(100000), 'Use up to 100,000 characters.'),
    status: statusSchema,
  })
}
