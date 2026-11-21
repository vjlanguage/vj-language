import i18n from "i18next";
import LanguageDetector from "i18next-browser-languagedetector";
import { initReactI18next } from "react-i18next";

const en = {
  language: "Language", articles: "Articles", search: "Search", archive: "Archive",
  categories: "Categories", tags: "Tags", navigation: "Primary navigation", skip: "Skip to content",
  searchTitle: "Search the site", searchDescription: "Find public articles and pages.",
  searchLabel: "Search articles and pages", searchPlaceholder: "Try a title or topic",
  comments: "Comments", leaveComment: "Leave a comment", name: "Name", comment: "Comment",
  submit: "Submit comment", submitting: "Submitting…", pending: "Your comment was submitted for moderation.",
  closed: "Comments are closed for this article.", empty: "No comments yet.", reply: "Reply",
  replyTo: "Reply to {{name}}", cancelReply: "Cancel reply", moderation: "Comments appear after moderation.",
  latest: "Latest articles",
};

const zh: Record<keyof typeof en, string> = {
  language: "语言", articles: "文章", search: "搜索", archive: "归档", categories: "分类", tags: "标签",
  navigation: "主导航", skip: "跳到正文", searchTitle: "站内搜索", searchDescription: "查找公开文章和页面。",
  searchLabel: "搜索文章和页面", searchPlaceholder: "输入标题或主题", comments: "评论",
  leaveComment: "发表评论", name: "称呼", comment: "评论内容", submit: "提交评论", submitting: "提交中…",
  pending: "评论已提交，等待审核。", closed: "本文已关闭评论。", empty: "暂无评论。", reply: "回复",
  replyTo: "回复 {{name}}", cancelReply: "取消回复", moderation: "评论通过审核后公开显示。", latest: "最新文章",
};

type Dictionary = Record<keyof typeof en, string>;

const hi: Dictionary = {
  language: "भाषा", articles: "लेख", search: "खोजें", archive: "संग्रह", categories: "श्रेणियाँ", tags: "टैग",
  navigation: "मुख्य नेविगेशन", skip: "मुख्य सामग्री पर जाएँ", searchTitle: "साइट पर खोजें",
  searchDescription: "सार्वजनिक लेख और पृष्ठ खोजें।", searchLabel: "लेख और पृष्ठ खोजें",
  searchPlaceholder: "शीर्षक या विषय लिखें", comments: "टिप्पणियाँ", leaveComment: "टिप्पणी लिखें",
  name: "नाम", comment: "टिप्पणी", submit: "टिप्पणी भेजें", submitting: "भेज रहे हैं…",
  pending: "आपकी टिप्पणी समीक्षा के लिए भेज दी गई है।", closed: "इस लेख पर टिप्पणियाँ बंद हैं।",
  empty: "अभी कोई टिप्पणी नहीं है।", reply: "जवाब दें", replyTo: "{{name}} को जवाब दें",
  cancelReply: "जवाब रद्द करें", moderation: "टिप्पणियाँ समीक्षा के बाद दिखाई देती हैं।", latest: "नवीनतम लेख",
};

const es: Dictionary = {
  language: "Idioma", articles: "Artículos", search: "Buscar", archive: "Archivo", categories: "Categorías", tags: "Etiquetas",
  navigation: "Navegación principal", skip: "Ir al contenido", searchTitle: "Buscar en el sitio",
  searchDescription: "Encuentra artículos y páginas públicas.", searchLabel: "Buscar artículos y páginas",
  searchPlaceholder: "Escribe un título o tema", comments: "Comentarios", leaveComment: "Deja un comentario",
  name: "Nombre", comment: "Comentario", submit: "Enviar comentario", submitting: "Enviando…",
  pending: "Tu comentario se ha enviado para moderación.", closed: "Los comentarios están cerrados para este artículo.",
  empty: "Todavía no hay comentarios.", reply: "Responder", replyTo: "Responder a {{name}}",
  cancelReply: "Cancelar respuesta", moderation: "Los comentarios se muestran después de la moderación.", latest: "Últimos artículos",
};

const ar: Dictionary = {
  language: "اللغة", articles: "المقالات", search: "بحث", archive: "الأرشيف", categories: "التصنيفات", tags: "الوسوم",
  navigation: "التنقل الرئيسي", skip: "انتقل إلى المحتوى", searchTitle: "البحث في الموقع",
  searchDescription: "ابحث عن المقالات والصفحات العامة.", searchLabel: "ابحث عن المقالات والصفحات",
  searchPlaceholder: "اكتب عنوانًا أو موضوعًا", comments: "التعليقات", leaveComment: "اترك تعليقًا",
  name: "الاسم", comment: "التعليق", submit: "إرسال التعليق", submitting: "جارٍ الإرسال…",
  pending: "أُرسل تعليقك للمراجعة.", closed: "التعليقات مغلقة على هذا المقال.",
  empty: "لا توجد تعليقات بعد.", reply: "رد", replyTo: "الرد على {{name}}",
  cancelReply: "إلغاء الرد", moderation: "تظهر التعليقات بعد مراجعتها.", latest: "أحدث المقالات",
};

const fr: Dictionary = {
  language: "Langue", articles: "Articles", search: "Rechercher", archive: "Archives", categories: "Catégories", tags: "Étiquettes",
  navigation: "Navigation principale", skip: "Aller au contenu", searchTitle: "Rechercher sur le site",
  searchDescription: "Trouvez des articles et des pages publics.", searchLabel: "Rechercher des articles et des pages",
  searchPlaceholder: "Saisissez un titre ou un sujet", comments: "Commentaires", leaveComment: "Laisser un commentaire",
  name: "Nom", comment: "Commentaire", submit: "Envoyer le commentaire", submitting: "Envoi en cours…",
  pending: "Votre commentaire a été envoyé pour modération.", closed: "Les commentaires sont fermés pour cet article.",
  empty: "Aucun commentaire pour le moment.", reply: "Répondre", replyTo: "Répondre à {{name}}",
  cancelReply: "Annuler la réponse", moderation: "Les commentaires s’affichent après modération.", latest: "Derniers articles",
};

const bn: Dictionary = {
  language: "ভাষা", articles: "নিবন্ধ", search: "খুঁজুন", archive: "সংগ্রহশালা", categories: "বিভাগ", tags: "ট্যাগ",
  navigation: "প্রধান নেভিগেশন", skip: "মূল বিষয়বস্তুতে যান", searchTitle: "সাইটে খুঁজুন",
  searchDescription: "সর্বজনীন নিবন্ধ ও পৃষ্ঠা খুঁজুন।", searchLabel: "নিবন্ধ ও পৃষ্ঠা খুঁজুন",
  searchPlaceholder: "শিরোনাম বা বিষয় লিখুন", comments: "মন্তব্য", leaveComment: "মন্তব্য লিখুন",
  name: "নাম", comment: "মন্তব্য", submit: "মন্তব্য পাঠান", submitting: "পাঠানো হচ্ছে…",
  pending: "আপনার মন্তব্য পর্যালোচনার জন্য পাঠানো হয়েছে।", closed: "এই নিবন্ধে মন্তব্য বন্ধ রয়েছে।",
  empty: "এখনও কোনো মন্তব্য নেই।", reply: "উত্তর দিন", replyTo: "{{name}}-কে উত্তর দিন",
  cancelReply: "উত্তর বাতিল করুন", moderation: "পর্যালোচনার পর মন্তব্য দেখা যায়।", latest: "সর্বশেষ নিবন্ধ",
};

export const languages = {
  en: "English", "zh-CN": "简体中文", hi: "हिन्दी", es: "Español", ar: "العربية", fr: "Français", bn: "বাংলা",
} as const;
export const resources = {
  en: { translation: en }, "zh-CN": { translation: zh }, hi: { translation: hi },
  es: { translation: es }, ar: { translation: ar }, fr: { translation: fr }, bn: { translation: bn },
};

function updateDocumentLanguage(language: string) {
  if (typeof document === "undefined") return;
  document.documentElement.lang = language;
  document.documentElement.dir = i18n.dir(language);
}

i18n.on("languageChanged", () => updateDocumentLanguage(i18n.resolvedLanguage ?? "en"));
export const i18nReady = i18n.use(LanguageDetector).use(initReactI18next).init({
  resources,
  supportedLngs: Object.keys(languages),
  fallbackLng: "en",
  detection: { order: ["localStorage", "navigator"], caches: ["localStorage"], lookupLocalStorage: "vjblog-language",
    convertDetectedLanguage: (language) => /^zh(?:-|$)/i.test(language) ? "zh-CN" : language },
  interpolation: { escapeValue: false },
});

export default i18n;
