const imageStyles = {
  thumb: "vjblog-thumb-320",
  card: "vjblog-card-640",
  cover: "vjblog-cover-1280",
  article: "vjblog-article-1600",
} as const;

export type ImageSlot = keyof typeof imageStyles;

export function styledMediaImage(src: string, slot: ImageSlot): string {
  if (!/^\/media\/oss\/(?:[\w-]+\/)?[\w.-]+\.(?:jpe?g|png|webp)$/i.test(src)) return src;
  return `${src}?style=${imageStyles[slot]}`;
}

export function narrowMediaImage(src: string): string | undefined {
  const variant = styledMediaImage(src, "card");
  return variant === src ? undefined : variant;
}

export const narrowMediaQuery = "(max-width: 640px)";
