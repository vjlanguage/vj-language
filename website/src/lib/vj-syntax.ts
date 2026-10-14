// VJ Language syntax definition for Prism.js
export const vjLanguage = {
  comment: [
    {
      pattern: /(^|[^\\])\/\*[\s\S]*?(?:\*\/|$)/,
      lookbehind: true,
      greedy: true
    },
    {
      pattern: /(^|[^\\:])\/\/.*/,
      lookbehind: true,
      greedy: true
    }
  ],
  string: {
    pattern: /(["'])(?:\\(?:\r\n|[\s\S])|(?!\1)[^\\\r\n])*\1/,
    greedy: true
  },
  'char': {
    pattern: /'(?:\\(?:.|[0-9]+|x[0-9A-Fa-f]{2})|[^\\'\r\n\t])'/,
    greedy: true
  },
  
  // VJ Language Keywords
  keyword: /\b(?:async|await|break|const|continue|defer|else|enum|false|for|func|if|impl|import|in|let|loop|match|module|mut|pub|return|self|static|struct|trait|true|type|use|var|where|while)\b/,
  
  // VJ Types
  'class-name': {
    pattern: /\b[A-Z][A-Za-z0-9_]*\b/,
    alias: 'type'
  },
  
  // VJ Built-in types
  'builtin': /\b(?:bool|char|f32|f64|i8|i16|i32|i64|int|isize|str|string|u8|u16|u32|u64|uint|usize|void)\b/,
  
  // VJ Literals
  'boolean': /\b(?:true|false)\b/,
  'number': {
    pattern: /\b0x[\da-f]+(?:_[\da-f]+)*|(?:\b\d+(?:_\d+)*\.?\d*(?:_\d+)*|\B\.\d+(?:_\d+)*)(?:[Ee][+-]?\d+(?:_\d+)*)?[fFdD]?/,
    alias: 'number'
  },
  
  // VJ Functions and macros
  'function': {
    pattern: /\b[a-z_][a-zA-Z0-9_]*(?=\s*\()/,
    alias: 'function'
  },
  
  // VJ Operators
  'operator': /[-+*/%=!<>]=?|[&|^~]|<<|>>|\?\?/,
  
  // VJ Punctuation
  'punctuation': /[{}[\];(),.:]/
}

// Register VJ language with Prism if available
if (typeof window !== 'undefined' && window.Prism) {
  window.Prism.languages.vj = vjLanguage
  const stringGrammar = window.Prism.languages.vj.string
  if (stringGrammar && typeof stringGrammar === 'object' && !Array.isArray(stringGrammar)) {
    const stringGrammarObject = stringGrammar as { inside?: Record<string, unknown> }
    stringGrammarObject.inside = {
      interpolation: {
        pattern: /\{[^}]*\}/,
        inside: {
          'interpolation-punctuation': {
            pattern: /^\{|\}$/,
            alias: 'punctuation'
          },
          rest: window.Prism.languages.vj
        }
      }
    }
  }
}
