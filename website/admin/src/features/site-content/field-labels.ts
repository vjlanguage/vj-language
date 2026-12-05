export function fieldLabel(key: string) {
  const words = key.replace(/([a-z])([A-Z])/g, '$1 $2').replaceAll('-', ' ')
  return words.charAt(0).toUpperCase() + words.slice(1)
}

export const localeLabels = { en: 'English', zh: '简体中文' } as const
export const contentPanel = 'grid min-w-0 gap-4 rounded-xl border bg-card p-4 shadow-xs sm:p-6'
export const twoColumns = 'grid min-w-0 gap-4 sm:grid-cols-2'
