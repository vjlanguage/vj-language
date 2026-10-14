# VJ Language Security Best Practices

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Application-level security guidelines for VJ developers

## Table of Contents

1. [Introduction](#introduction)
2. [Input Validation](#input-validation)
3. [Authentication and Authorization](#authentication-and-authorization)
4. [Data Protection](#data-protection)
5. [SQL Injection Prevention](#sql-injection-prevention)
6. [XSS Prevention](#xss-prevention)
7. [CSRF Protection](#csrf-protection)
8. [Secure File Handling](#secure-file-handling)
9. [Secure Communication](#secure-communication)
10. [Secrets Management](#secrets-management)
11. [Logging and Monitoring](#logging-and-monitoring)
12. [Dependency Security](#dependency-security)
13. [Security Checklist](#security-checklist)

---

## Introduction

Security is a critical aspect of software development. This guide covers best practices for building secure applications with VJ Language.

### Security Principles

1. **Defense in Depth** - Multiple layers of security
2. **Least Privilege** - Minimal necessary permissions
3. **Fail Securely** - Safe defaults on errors
4. **Don't Trust User Input** - Validate everything
5. **Keep It Simple** - Complexity breeds vulnerabilities

---

## Input Validation

### Always Validate User Input

```vj
// ❌ INSECURE - Trusting user input
func processAge(ageStr: string) {
    let age = int(ageStr)
    saveToDatabase(age)
}

// ✅ SECURE - Validating input
func processAge(ageStr: string) -> Result<int, string> {
    // Check for null/empty
    if ageStr == null || ageStr.trim() == "" {
        return Error("Age is required")
    }
    
    // Parse with error handling
    let age = tryParseInt(ageStr)
    if age == null {
        return Error("Age must be a number")
    }
    
    // Validate range
    if age < 0 || age > 150 {
        return Error("Age must be between 0 and 150")
    }
    
    return Ok(age)
}
```

### Input Validation Functions

```vj
import { validate } from "std.validation"

// Email validation
func validateEmail(email: string) -> bool {
    let pattern = r"^[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,}$"
    return Regex.new(pattern).test(email)
}

// Username validation
func validateUsername(username: string) -> Result<string, string> {
    if username.length < 3 {
        return Error("Username must be at least 3 characters")
    }
    if username.length > 32 {
        return Error("Username must be at most 32 characters")
    }
    if !Regex.new(r"^[a-zA-Z0-9_]+$").test(username) {
        return Error("Username can only contain letters, numbers, and underscores")
    }
    return Ok(username)
}

// Sanitize HTML
func sanitizeHtml(input: string) -> string {
    return input
        .replace("&", "&amp;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
        .replace("\"", "&quot;")
        .replace("'", "&#x27;")
}
```

### Whitelist vs Blacklist

```vj
// ❌ INSECURE - Blacklist approach (can be bypassed)
func sanitizeInput(input: string) -> string {
    return input
        .replace("<script>", "")
        .replace("</script>", "")
}

// ✅ SECURE - Whitelist approach
func sanitizeInput(input: string) -> string {
    // Only allow specific characters
    let allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,!?-"
    mut result = ""
    for char in input {
        if allowed.contains(char) {
            result += char
        }
    }
    return result
}
```

---

## Authentication and Authorization

### Password Hashing

```vj
import { hashPassword, verifyPassword } from "std.crypto"

// ❌ INSECURE - Storing plain passwords
func createUser(username: string, password: string) {
    db.insert("users", { username: username, password: password })
}

// ✅ SECURE - Hash passwords with bcrypt/argon2
func createUser(username: string, password: string) {
    // Hash with automatic salt
    let hash = hashPassword(password, algorithm: "argon2id")
    db.insert("users", { username: username, password_hash: hash })
}

func login(username: string, password: string) -> bool {
    let user = db.findOne("users", { username: username })
    if user == null {
        // Prevent timing attacks - still verify something
        verifyPassword(password, DUMMY_HASH)
        return false
    }
    return verifyPassword(password, user.password_hash)
}
```

### Session Management

```vj
import { randomToken, sha256 } from "std.crypto"

struct Session {
    id: string
    userId: int
    createdAt: DateTime
    expiresAt: DateTime
    ipAddress: string
    userAgent: string
}

func createSession(userId: int, req: Request) -> Session {
    let sessionId = randomToken(32)  // 256 bits of entropy
    
    let session = Session {
        id: sessionId,
        userId: userId,
        createdAt: now(),
        expiresAt: now().add(hours(24)),
        ipAddress: req.ip,
        userAgent: req.headers["User-Agent"]
    }
    
    // Store hashed session ID
    let hashedId = sha256(sessionId)
    db.insert("sessions", { ...session, id: hashedId })
    
    return session
}

func validateSession(sessionId: string, req: Request) -> bool {
    let hashedId = sha256(sessionId)
    let session = db.findOne("sessions", { id: hashedId })
    
    if session == null {
        return false
    }
    
    // Check expiration
    if now() > session.expiresAt {
        db.delete("sessions", { id: hashedId })
        return false
    }
    
    // Optional: Check IP and User-Agent for additional security
    return true
}
```

### Authorization Checks

```vj
// ❌ INSECURE - Missing authorization check
func deletePost(postId: int, req: Request) {
    db.delete("posts", { id: postId })
}

// ✅ SECURE - Proper authorization
func deletePost(postId: int, req: Request) -> Result<void, string> {
    let userId = req.session.userId
    let post = db.findOne("posts", { id: postId })
    
    if post == null {
        return Error("Post not found")
    }
    
    // Check ownership or admin role
    if post.authorId != userId && !req.user.isAdmin {
        return Error("Not authorized to delete this post")
    }
    
    db.delete("posts", { id: postId })
    return Ok()
}
```

---

## Data Protection

### Encryption at Rest

```vj
import { encrypt, decrypt, generateKey } from "std.crypto"

// Encrypt sensitive data before storing
func storeSecretData(userId: int, data: string) {
    let key = getEncryptionKey()  // From secure key management
    let encrypted = encrypt(data, key, algorithm: "aes-256-gcm")
    db.insert("secrets", { 
        userId: userId, 
        data: encrypted.ciphertext,
        nonce: encrypted.nonce,
        tag: encrypted.tag
    })
}

func retrieveSecretData(userId: int) -> string? {
    let record = db.findOne("secrets", { userId: userId })
    if record == null {
        return null
    }
    
    let key = getEncryptionKey()
    return decrypt({
        ciphertext: record.data,
        nonce: record.nonce,
        tag: record.tag
    }, key, algorithm: "aes-256-gcm")
}
```

### Secure Memory Handling

```vj
import { secureZero } from "std.crypto"

func processPassword(password: string) {
    // Process the password...
    let hash = hashPassword(password)
    
    // Clear sensitive data from memory when done
    secureZero(password)
    
    return hash
}
```

### Data Masking

```vj
// Mask sensitive data in logs
func maskCreditCard(cardNumber: string) -> string {
    if cardNumber.length < 4 {
        return "****"
    }
    let lastFour = cardNumber.slice(-4)
    return "**** **** **** ${lastFour}"
}

func maskEmail(email: string) -> string {
    let parts = email.split("@")
    if parts.length != 2 {
        return "***@***"
    }
    let name = parts[0]
    let domain = parts[1]
    let maskedName = name[0] + "***"
    return "${maskedName}@${domain}"
}
```

---

## SQL Injection Prevention

### Use Parameterized Queries

```vj
import { Database } from "std.db"

// ❌ INSECURE - String concatenation (SQL Injection!)
func findUser(username: string) -> User? {
    let query = "SELECT * FROM users WHERE username = '${username}'"
    return db.query(query)
}

// ✅ SECURE - Parameterized query
func findUser(username: string) -> User? {
    return db.query(
        "SELECT * FROM users WHERE username = ?",
        [username]
    )
}

// ✅ SECURE - Named parameters
func findUserByIdAndEmail(id: int, email: string) -> User? {
    return db.query(
        "SELECT * FROM users WHERE id = :id AND email = :email",
        { id: id, email: email }
    )
}
```

### Query Builder Pattern

```vj
// Use query builders for complex queries
let users = db.table("users")
    .where("status", "=", "active")
    .where("age", ">=", minAge)  // Parameters are escaped
    .orderBy("name")
    .limit(10)
    .get()
```

---

## XSS Prevention

### Escape Output

```vj
import { escapeHtml, escapeJs, escapeUrl } from "std.security"

func renderUserProfile(user: User) -> string {
    // ❌ INSECURE - Unescaped user input
    return "<h1>${user.name}</h1><p>${user.bio}</p>"
    
    // ✅ SECURE - Escaped output
    return "<h1>${escapeHtml(user.name)}</h1><p>${escapeHtml(user.bio)}</p>"
}
```

### Content Security Policy

```vj
func configureCSP(res: Response) {
    res.header("Content-Security-Policy", 
        "default-src 'self'; " +
        "script-src 'self'; " +
        "style-src 'self' 'unsafe-inline'; " +
        "img-src 'self' data: https:; " +
        "font-src 'self'; " +
        "connect-src 'self' https://api.example.com; " +
        "frame-ancestors 'none'; " +
        "base-uri 'self'; " +
        "form-action 'self'"
    )
}
```

### HTTP Security Headers

```vj
func securityHeaders(req: Request, res: Response, next: () -> void) {
    // Prevent XSS
    res.header("X-XSS-Protection", "1; mode=block")
    
    // Prevent clickjacking
    res.header("X-Frame-Options", "DENY")
    
    // Prevent MIME type sniffing
    res.header("X-Content-Type-Options", "nosniff")
    
    // Referrer policy
    res.header("Referrer-Policy", "strict-origin-when-cross-origin")
    
    // HSTS (for HTTPS sites)
    res.header("Strict-Transport-Security", "max-age=31536000; includeSubDomains")
    
    next()
}
```

---

## CSRF Protection

### Token-Based Protection

```vj
import { randomToken, sha256 } from "std.crypto"

func generateCsrfToken(session: Session) -> string {
    let token = randomToken(32)
    session.csrfToken = sha256(token)
    return token
}

func validateCsrfToken(req: Request) -> bool {
    let token = req.body["_csrf"] ?? req.headers["X-CSRF-Token"]
    if token == null {
        return false
    }
    return sha256(token) == req.session.csrfToken
}

// Middleware
func csrfProtection(req: Request, res: Response, next: () -> void) {
    // Skip for GET, HEAD, OPTIONS
    // Requires: import array from "std/array"
    if array.contains(["GET", "HEAD", "OPTIONS"], req.method) {
        next()
        return
    }
    
    if !validateCsrfToken(req) {
        res.status(403).json({ error: "Invalid CSRF token" })
        return
    }
    
    next()
}
```

### SameSite Cookies

```vj
func setSessionCookie(res: Response, sessionId: string) {
    res.cookie("session", sessionId, {
        httpOnly: true,      // Prevent JavaScript access
        secure: true,        // HTTPS only
        sameSite: "Strict",  // CSRF protection
        maxAge: 86400,       // 24 hours
        path: "/"
    })
}
```

---

## Secure File Handling

### Path Traversal Prevention

```vj
import { resolvePath, isSubPath } from "std.fs"

// ❌ INSECURE - Path traversal vulnerability
func serveFile(filename: string) -> Response {
    let path = "/uploads/${filename}"
    return Response.file(path)
}

// ✅ SECURE - Validate path
func serveFile(filename: string) -> Response {
    let baseDir = "/uploads"
    let requestedPath = resolvePath(baseDir, filename)
    
    // Ensure the resolved path is within the base directory
    if !isSubPath(baseDir, requestedPath) {
        return Response.error(403, "Access denied")
    }
    
    if !exists(requestedPath) {
        return Response.error(404, "File not found")
    }
    
    return Response.file(requestedPath)
}
```

### File Upload Security

```vj
const ALLOWED_EXTENSIONS = ["jpg", "jpeg", "png", "gif", "pdf"]
const MAX_FILE_SIZE = 10 * 1024 * 1024  // 10 MB

func handleUpload(file: UploadedFile) -> Result<string, string> {
    // Check file size
    if file.size > MAX_FILE_SIZE {
        return Error("File too large (max 10 MB)")
    }
    
    // Check extension
    let ext = file.extension.toLowerCase()
    // Requires: import array from "std/array"
    if !array.contains(ALLOWED_EXTENSIONS, ext) {
        return Error("File type not allowed")
    }
    
    // Check MIME type (don't trust Content-Type header)
    let actualMime = detectMimeType(file.bytes)
    if !isAllowedMime(actualMime) {
        return Error("File type not allowed")
    }
    
    // Generate random filename
    let newFilename = "${randomToken(16)}.${ext}"
    let savePath = "/uploads/${newFilename}"
    
    file.saveTo(savePath)
    return Ok(newFilename)
}
```

---

## Secure Communication

### TLS/HTTPS

```vj
import { Server, TlsConfig } from "std.http"

func createSecureServer() -> Server {
    let tlsConfig = TlsConfig {
        cert: readFile("/path/to/cert.pem"),
        key: readFile("/path/to/key.pem"),
        minVersion: "TLSv1.2",
        ciphers: [
            "TLS_AES_256_GCM_SHA384",
            "TLS_CHACHA20_POLY1305_SHA256",
            "TLS_AES_128_GCM_SHA256"
        ]
    }
    
    return Server.new(443, tls: tlsConfig)
}
```

### Certificate Validation

```vj
import { HttpClient } from "std.http"

// Always validate certificates in production
let client = HttpClient.new({
    validateCertificates: true,  // Never set to false in production!
    caCerts: "/path/to/ca-bundle.crt"
})
```

---

## Secrets Management

### Environment Variables

```vj
import { env } from "std.os"

// ❌ INSECURE - Hardcoded secrets
const API_KEY = "sk-1234567890abcdef"

// ✅ SECURE - Environment variables
func getApiKey() -> string {
    let key = env("API_KEY")
    if key == null || key == "" {
        panic("API_KEY environment variable not set")
    }
    return key
}
```

### Configuration Files

```vj
import { loadSecrets } from "std.config"

// Load from encrypted secrets file
let secrets = loadSecrets("/path/to/secrets.enc", decryptionKey)

// Never log secrets
func initializeServices() {
    let dbPassword = secrets.get("DB_PASSWORD")
    // ❌ println("DB password: ${dbPassword}")  // NEVER DO THIS!
    
    connectToDatabase(password: dbPassword)
}
```

---

## Logging and Monitoring

### Secure Logging

```vj
import { Logger } from "std.logging"

let logger = Logger.new("app")

// ❌ INSECURE - Logging sensitive data
func processPayment(card: CreditCard) {
    logger.info("Processing payment for card: ${card.number}")
}

// ✅ SECURE - Mask sensitive data
func processPayment(card: CreditCard) {
    let maskedCard = maskCreditCard(card.number)
    logger.info("Processing payment for card: ${maskedCard}")
}
```

### Audit Logging

```vj
struct AuditLog {
    timestamp: DateTime
    userId: int
    action: string
    resource: string
    resourceId: string
    ipAddress: string
    result: string
    details: string?
}

func auditLog(req: Request, action: string, resource: string, 
              resourceId: string, result: string, details: string? = null) {
    let log = AuditLog {
        timestamp: now(),
        userId: req.session?.userId ?? 0,
        action: action,
        resource: resource,
        resourceId: resourceId,
        ipAddress: req.ip,
        result: result,
        details: details
    }
    
    // Write to secure audit log
    db.insert("audit_logs", log)
}

// Usage
func deleteAccount(userId: int, req: Request) {
    auditLog(req, "DELETE", "user", str(userId), "success")
    db.delete("users", { id: userId })
}
```

---

## Dependency Security

### Check for Vulnerabilities

```bash
# Scan dependencies for known vulnerabilities
vj audit

# Update dependencies with security fixes
vj update --security
```

### Lock Dependencies

```toml
# vj.lock - Pin exact versions
[dependencies]
http = { version = "1.2.3", checksum = "sha256:abc123..." }
json = { version = "2.0.1", checksum = "sha256:def456..." }
```

### Minimal Dependencies

```vj
// Only import what you need
import { sha256 } from "std.crypto"  // Not: import * from "std.crypto"
```

---

## Security Checklist

### Authentication & Authorization
- [ ] Passwords hashed with bcrypt/argon2
- [ ] Sessions expire and rotate
- [ ] Authorization checks on all endpoints
- [ ] Rate limiting on authentication endpoints
- [ ] Multi-factor authentication for sensitive operations

### Input/Output
- [ ] All user input validated
- [ ] Parameterized SQL queries
- [ ] HTML output escaped
- [ ] File paths validated
- [ ] File uploads restricted by type and size

### Communication
- [ ] HTTPS enforced
- [ ] Security headers configured
- [ ] CSRF protection enabled
- [ ] Cookies are HttpOnly and Secure

### Data
- [ ] Sensitive data encrypted at rest
- [ ] Secrets not in source code
- [ ] Logs don't contain sensitive data
- [ ] Audit logging enabled

### Infrastructure
- [ ] Dependencies regularly updated
- [ ] Security scanning in CI/CD
- [ ] Error messages don't leak information
- [ ] Sandboxing for untrusted code

---

## Additional Resources

- [VJ Security Reference](SECURITY.md) - Low-level security APIs
- [OWASP Top 10](https://owasp.org/www-project-top-ten/)
- [Security Testing Guide](../../tests/security)

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
