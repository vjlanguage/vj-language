// Generated from api-contract.json. Do not edit.

export interface PostSummary {
  id: string;
  slug: string;
  title: string;
  excerpt: string;
  published_at: string;
  author_username: string;
  author_display_name: string;
  cover_media_id: string;
  cover_storage_path: string;
  cover_alt_text: string;
  cover_mime_type: string;
  cover_intrinsic_width?: string;
  updated_at: string;
  views: string;
  likes: string;
}

export interface TaxonomyItem {
  id: string;
  name: string;
  slug: string;
  description: string;
  public_post_count?: string;
}

export interface Post {
  id: string;
  slug: string;
  title: string;
  excerpt: string;
  published_at: string;
  author_username: string;
  author_display_name: string;
  cover_media_id: string;
  cover_storage_path: string;
  cover_alt_text: string;
  cover_mime_type: string;
  cover_intrinsic_width?: string;
  cover_caption: string;
  body_page?: string;
  body_total_pages?: string;
  body_image_widths?: Record<string, number>;
  updated_at: string;
  body_html: string;
  created_at: string;
  cover_original_name: string;
  cover_size_bytes: string;
  seo_title: string;
  seo_description: string;
  categories: TaxonomyItem[];
  tags: TaxonomyItem[];
  views: string;
  likes: string;
}

export interface Page {
  id: string;
  title: string;
  slug: string;
  excerpt: string;
  body_html: string;
  show_in_nav: string;
  nav_order: string;
  nav_label: string;
  cover_media_id: string;
  cover_storage_path: string;
  cover_alt_text: string;
  cover_mime_type: string;
  cover_intrinsic_width?: string;
  cover_caption: string;
  body_page?: string;
  body_total_pages?: string;
  body_image_widths?: Record<string, number>;
  seo_title: string;
  seo_description: string;
  created_at: string;
  updated_at: string;
}

export interface PostsPayload {
  items: PostSummary[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
}

export interface PostResponse {
  post: Post;
}

export interface PageResponse {
  page: Page;
}

export interface TaxonomyResponse {
  items: TaxonomyItem[];
}

export interface SearchResult {
  id: string;
  slug: string;
  title: string;
  excerpt: string;
  published_at: string;
  author_username: string;
  author_display_name: string;
  cover_media_id: string;
  cover_storage_path: string;
  cover_alt_text: string;
  cover_mime_type: string;
  cover_intrinsic_width?: string;
  updated_at: string;
  kind: string;
  views?: string;
  likes?: string;
}

export interface SearchPayload {
  query: string;
  items: SearchResult[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
}

export interface ArchivePeriod {
  year: string;
  month: string;
  post_count: string;
  label: string;
}

export interface ArchivePost {
  id: string;
  title: string;
  slug: string;
  excerpt: string;
  published_at: string;
  author_username: string;
  author_display_name: string;
  cover_storage_path: string;
  cover_alt_text: string;
  cover_mime_type: string;
  cover_intrinsic_width?: string;
  views?: string;
  likes?: string;
}

export interface ArchiveIndexPayload {
  items: ArchivePeriod[];
}

export interface TaxonomyDirectoryPayload {
  items: TaxonomyItem[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
}

export interface TaxonomyPostsPayload {
  term: TaxonomyItem;
  items: ArchivePost[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
}

export interface ArchiveDirectoryPayload {
  items: ArchivePeriod[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
}

export interface ArchivePayload {
  items: ArchivePost[];
  page: string;
  page_size: string;
  total_items: string;
  total_pages: string;
  year: string;
  month: string;
}

export interface FeedPayload {
  site_title: string;
  site_description: string;
  limit: string;
  items: PostSummary[];
}

export interface MetadataPayload {
  site_title: string;
  site_tagline: string;
  site_description: string;
  site_about_url: string;
  site_github_url: string;
  site_x_url: string;
}

export interface ErrorResponse {
  error: string;
  message: string;
}
