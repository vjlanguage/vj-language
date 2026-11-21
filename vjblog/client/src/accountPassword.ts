export function isValidAccountPassword(password: string) {
  return [...password].length >= 12 &&
    new TextEncoder().encode(password).length <= 72 &&
    !password.includes("\0");
}
