import imageStyles from "../../config/oss-image-styles.json";

export type ImageSlot = keyof typeof imageStyles;

export function mediaPath(src: string): string {
  const origin = typeof window === "undefined" ? "" : window.location.origin;
  return origin && src.startsWith(`${origin}/`) ? src.slice(origin.length) : src;
}

export function styledMediaImage(src: string, slot: ImageSlot): string {
  if (!/^\/media\/oss\/(?:[\w-]+\/)?[\w.-]+\.(?:jpe?g|png|webp)$/i.test(mediaPath(src))) return src;
  return `${src}?style=${imageStyles[slot]}`;
}

export function narrowMediaImage(src: string): string | undefined {
  const variant = styledMediaImage(src, "card");
  return variant === src ? undefined : variant;
}

export function responsiveMediaWidths(src: string, intrinsicWidth: number): string | undefined {
  if (!Number.isSafeInteger(intrinsicWidth) || intrinsicWidth < 1 || styledMediaImage(src, "thumb") === src) return;
  const candidates = new Map<number, string>();
  for (const slot of ["thumb", "card", "cover", "article"] as const) {
    const limit = Number(imageStyles[slot].split("-").at(-1));
    const width = Math.min(intrinsicWidth, limit);
    if (!candidates.has(width)) candidates.set(width, styledMediaImage(src, slot));
  }
  return Array.from(candidates, ([width, url]) => `${url} ${width}w`).join(", ");
}

export function restoreOriginalMediaImage(image: HTMLImageElement, original: string) {
  if (styledMediaImage(original, "article") === original || image.currentSrc === new URL(original, document.baseURI).href) return;
  if (image.parentElement?.tagName === "PICTURE") {
    for (const source of image.parentElement.querySelectorAll("source")) source.removeAttribute("srcset");
  }
  image.removeAttribute("srcset");
  if (image.getAttribute("src") !== original) image.src = original;
}

export const articleThumbnailQuery = "(max-width: 368px) and (max-resolution: 1dppx)";
export const articleMediumQuery = "(max-width: 640px), (max-resolution: 1dppx)";
export const compactArticleImageQuery =
  "(max-width: 420px) and (max-resolution: 2dppx), (max-width: 640px) and (max-resolution: 1dppx)";
// Cards reserve 98 CSS pixels for the column padding, card padding and borders.
export const cardThumbnailQuery =
  "(max-width: 311px) and (max-resolution: 1.5dppx), (max-width: 418px) and (max-resolution: 1dppx)";
export const compactCardImageQuery =
  "(max-width: 418px) and (max-resolution: 2dppx), (max-width: 524px) and (max-resolution: 1.5dppx), (max-width: 738px) and (max-resolution: 1dppx)";
