const INT32_MAX = 2147483647;
const MAX_KEYWORD_SEGMENTS = 30;

function isVisibleAscii(ch: number): boolean {
  return ch >= 0x21 && ch <= 0x7e;
}

function isAllowedHanCodePoint(cp: number): boolean {
  return (
    (cp >= 0x3400 && cp <= 0x4dbf) ||
    (cp >= 0x4e00 && cp <= 0x9fff) ||
    (cp >= 0xf900 && cp <= 0xfaff) ||
    (cp >= 0x20000 && cp <= 0x2a6df) ||
    (cp >= 0x2a700 && cp <= 0x2ee5f) ||
    (cp >= 0x2f800 && cp <= 0x2fa1f) ||
    (cp >= 0x30000 && cp <= 0x3347f)
  );
}

function isAllowedBookSpecialSymbol(cp: number): boolean {
  return (
    cp === 0x00b7 || // ·
    cp === 0x2014 || // —
    cp === 0xff08 || // （
    cp === 0xff09 || // ）
    cp === 0xff1a // ：
  );
}

function countCodePoints(s: string): number {
  let count = 0;
  for (const _ of s) {
    count++;
  }
  return count;
}

function findInvalidVisibleAsciiReason(s: string, disallowQuote = false): string | null {
  for (const ch of s) {
    const cp = ch.codePointAt(0)!;
    if (cp === 0x20 || cp === 0x3000 || /\s/.test(ch)) {
      return "不能包含空格或换行符";
    }
    if (disallowQuote && cp === 0x22) {
      return '不能包含英文双引号 "';
    }
    if (!isVisibleAscii(cp)) {
      return "仅支持英文、数字及常见可见符号（不含中文等非 ASCII 字符）";
    }
  }
  return null;
}

function findInvalidBookTextReason(s: string): string | null {
  for (const ch of s) {
    const cp = ch.codePointAt(0)!;
    if (cp === 0x20 || cp === 0x3000 || /\s/.test(ch)) {
      return "不能包含空格或换行符";
    }
    if (cp === 0x22) {
      return '不能包含英文双引号 "';
    }
    if (!isVisibleAscii(cp) && !isAllowedHanCodePoint(cp) && !isAllowedBookSpecialSymbol(cp)) {
      return `包含不支持的字符「${ch}」（支持汉字、英文、数字、常见符号及 · — （ ） ：）`;
    }
  }
  return null;
}

export function validateUserId(value: string, label = "账号"): string | null {
  if (value.length === 0) {
    return `请输入${label}`;
  }
  if (value.length > 30) {
    return `${label}长度不能超过 30 个字符`;
  }
  if (!/^[A-Za-z0-9_]+$/.test(value)) {
    return `${label}仅支持英文字母、数字和下划线`;
  }
  return null;
}

export function validatePassword(value: string, label = "密码"): string | null {
  if (value.length === 0) {
    return `请输入${label}`;
  }
  if (value.length > 30) {
    return `${label}长度不能超过 30 个字符`;
  }
  if (!/^[A-Za-z0-9_]+$/.test(value)) {
    return `${label}仅支持英文字母、数字和下划线`;
  }
  return null;
}

export function validateUsername(value: string, label = "昵称"): string | null {
  if (value.length === 0) {
    return `请输入${label}`;
  }
  if (value.length > 30) {
    return `${label}长度不能超过 30 个字符`;
  }
  const bad = findInvalidVisibleAsciiReason(value, false);
  if (bad) {
    return `${label}${bad}`;
  }
  return null;
}

export function validateIsbn(value: string): string | null {
  if (value.length === 0) {
    return "请输入 ISBN";
  }
  if (value.length > 20) {
    return "ISBN 长度不能超过 20 个字符";
  }
  const bad = findInvalidVisibleAsciiReason(value, false);
  if (bad) {
    return `ISBN ${bad}`;
  }
  return null;
}

export function validateBookName(value: string): string | null {
  if (value.length === 0) {
    return "书名不能为空";
  }
  if (countCodePoints(value) > 60) {
    return "书名长度不能超过 60 个字符";
  }
  const bad = findInvalidBookTextReason(value);
  if (bad) {
    return `书名${bad}`;
  }
  return null;
}

export function validateAuthor(value: string): string | null {
  if (value.length === 0) {
    return "作者不能为空";
  }
  if (countCodePoints(value) > 60) {
    return "作者长度不能超过 60 个字符";
  }
  const bad = findInvalidBookTextReason(value);
  if (bad) {
    return `作者${bad}`;
  }
  return null;
}

export function validateSingleKeyword(value: string): string | null {
  if (value.length === 0) {
    return "请输入主题标签";
  }
  if (countCodePoints(value) > 60) {
    return "主题标签长度不能超过 60 个字符";
  }
  if (value.includes("|")) {
    return "按标签检索一次只能输入单个标签，不能包含 |";
  }
  const bad = findInvalidBookTextReason(value);
  if (bad) {
    return `主题标签${bad}`;
  }
  return null;
}

export function validateKeywords(value: string): string | null {
  if (value.length === 0) {
    return "主题标签不能为空";
  }
  if (countCodePoints(value) > 60) {
    return "主题标签总长度不能超过 60 个字符";
  }
  const bad = findInvalidBookTextReason(value);
  if (bad) {
    return `主题标签${bad}`;
  }

  const segments = value.split("|");
  if (segments.length > MAX_KEYWORD_SEGMENTS) {
    return `主题标签最多支持 ${MAX_KEYWORD_SEGMENTS} 个`;
  }

  const seen = new Set<string>();
  for (const seg of segments) {
    if (seg.length === 0) {
      return "主题标签不能包含空项（请勿出现连续、开头或结尾的 |）";
    }
    if (seen.has(seg)) {
      return `主题标签存在重复项「${seg}」`;
    }
    seen.add(seg);
  }
  return null;
}

function parseNonNegativeMoneyCents(value: string): bigint | null {
  if (value.length === 0 || value.length > 13) {
    return null;
  }
  const dotIdx = value.indexOf(".");
  if (dotIdx !== -1 && value.indexOf(".", dotIdx + 1) !== -1) {
    return null;
  }

  const intPart = dotIdx === -1 ? value : value.slice(0, dotIdx);
  if (intPart.length === 0 || !/^\d+$/.test(intPart)) {
    return null;
  }
  if (intPart.length > 1 && intPart.startsWith("0")) {
    return null;
  }

  let fracCents = 0n;
  if (dotIdx !== -1) {
    const fracPart = value.slice(dotIdx + 1);
    if (fracPart.length === 0 || fracPart.length > 2 || !/^\d+$/.test(fracPart)) {
      return null;
    }
    fracCents =
      fracPart.length === 1 ? BigInt(fracPart) * 10n : BigInt(fracPart);
  }

  return BigInt(intPart) * 100n + fracCents;
}

export function validatePrice(value: string): string | null {
  if (value.length === 0) {
    return "请输入定价";
  }
  if (parseNonNegativeMoneyCents(value) === null) {
    return "定价格式无效（需为非负数字，最多两位小数，无多余前导零，如 59.90）";
  }
  return null;
}

export function validateTotalCost(value: string): string | null {
  if (value.length === 0) {
    return "请输入本批采购总价";
  }
  const cents = parseNonNegativeMoneyCents(value);
  if (cents === null) {
    return "采购总价格式无效（需为正数，最多两位小数，无多余前导零，如 320.00）";
  }
  if (cents <= 0n) {
    return "采购总价必须大于 0";
  }
  return null;
}

export function parseStrictPositiveInt32(
  raw: string,
  label = "数量",
): { value: number; error: null } | { value: null; error: string } {
  if (raw.length === 0) {
    return { value: null, error: `请输入${label}` };
  }
  if (raw.length > 10 || !/^\d+$/.test(raw) || (raw.length > 1 && raw.startsWith("0"))) {
    return { value: null, error: `${label}必须为正整数（不含小数或多余前导零）` };
  }
  const num = Number(raw);
  if (!Number.isSafeInteger(num) || num <= 0 || num > INT32_MAX) {
    return { value: null, error: `${label}必须在 1 到 ${INT32_MAX} 之间` };
  }
  return { value: num, error: null };
}

export function parseStrictNonNegativeInt32(
  raw: string,
  label = "笔数",
): { value: number; error: null } | { value: null; error: string } {
  if (raw.length === 0) {
    return { value: null, error: `请输入${label}` };
  }
  if (raw.length > 10 || !/^\d+$/.test(raw) || (raw.length > 1 && raw.startsWith("0"))) {
    return { value: null, error: `${label}必须为非负整数（不含小数或多余前导零）` };
  }
  const num = Number(raw);
  if (!Number.isSafeInteger(num) || num < 0 || num > INT32_MAX) {
    return { value: null, error: `${label}必须在 0 到 ${INT32_MAX} 之间` };
  }
  return { value: num, error: null };
}
