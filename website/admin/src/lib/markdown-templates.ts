import { queryOptions } from '@tanstack/react-query'
import { z } from 'zod'
import { adminRequest } from '@/lib/api'

const templateSchema = z.object({ id: z.string(), name: z.string(), bodySource: z.string() })
export type MarkdownTemplate = z.infer<typeof templateSchema>
export type MarkdownTemplateInput = Pick<MarkdownTemplate, 'name' | 'bodySource'>

export const markdownTemplatesQuery = queryOptions({
  queryKey: ['admin', 'markdown-templates'],
  queryFn: ({ signal }) => adminRequest('/templates', z.object({ items: z.array(templateSchema) }), { signal }),
})

export function createMarkdownTemplate(input: MarkdownTemplateInput) {
  return adminRequest('/templates', templateSchema, { method: 'POST', body: input })
}

export function updateMarkdownTemplate(template: MarkdownTemplate, input: MarkdownTemplateInput) {
  return adminRequest(`/templates/${encodeURIComponent(template.id)}`, templateSchema, {
    method: 'PUT', body: { ...input, expectedName: template.name, expectedBodySource: template.bodySource },
  })
}

export function deleteMarkdownTemplate(template: MarkdownTemplate) {
  return adminRequest(`/templates/${encodeURIComponent(template.id)}`, z.undefined(), {
    method: 'DELETE', body: { expectedName: template.name, expectedBodySource: template.bodySource },
  })
}
