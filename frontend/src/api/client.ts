import createClient, { type Middleware } from "openapi-fetch";
import type { DesktopRuntime } from "../env";
import type { components, paths } from "./schema";

// Re-export OpenAPI-generated schema types so UI code never duplicates backend contracts.
export type Privilege = components["schemas"]["Privilege"];
export type CreatablePrivilege = components["schemas"]["CreatablePrivilege"];
export type BehaviorType = components["schemas"]["BehaviorType"];
export type ErrorCode = components["schemas"]["ErrorCode"];
export type ErrorResponse = components["schemas"]["ErrorResponse"];
export type SessionFrame = components["schemas"]["SessionFrame"];
export type SessionState = components["schemas"]["SessionStateResponse"];
export type AccountSummary = components["schemas"]["AccountSummary"];
export type BookInfo = components["schemas"]["BookInfo"];
export type BuyBookResponse = components["schemas"]["BuyBookResponse"];
export type FinanceRecord = components["schemas"]["FinanceRecord"];
export type FinanceSummary = components["schemas"]["FinanceSummaryResponse"];
export type FinanceReport = components["schemas"]["FinanceReportResponse"];
export type OperationLogEntry = components["schemas"]["OperationLogEntry"];
export type EmployeeActivity = components["schemas"]["EmployeeActivity"];
export type EmployeeReport = components["schemas"]["EmployeeReportResponse"];
export type SystemLog = components["schemas"]["SystemLogResponse"];

export interface ApiTraceEntry {
  id: number;
  timestamp: string;
  method: string;
  path: string;
  status: number;
  durationMs: number;
  requestBody: string | null;
  responseBody: string | null;
}

type TraceListener = (entries: ApiTraceEntry[]) => void;

const MAX_TRACE_ENTRIES = 60;
let traceSeq = 1;
let traceEntries: ApiTraceEntry[] = [];
const traceListeners = new Set<TraceListener>();

function pushTrace(entry: ApiTraceEntry): void {
  traceEntries = [entry, ...traceEntries].slice(0, MAX_TRACE_ENTRIES);
  for (const listener of traceListeners) {
    listener(traceEntries);
  }
}

export function getApiTraces(): ApiTraceEntry[] {
  return traceEntries;
}

export function clearApiTraces(): void {
  traceEntries = [];
  for (const listener of traceListeners) {
    listener(traceEntries);
  }
}

export function subscribeApiTraces(listener: TraceListener): () => void {
  traceListeners.add(listener);
  listener(traceEntries);
  return () => {
    traceListeners.delete(listener);
  };
}

function prettyJsonText(raw: string): string | null {
  const trimmed = raw.trim();
  if (!trimmed) return null;
  try {
    return JSON.stringify(JSON.parse(trimmed), null, 2);
  } catch {
    return trimmed;
  }
}

interface PendingMeta {
  startedAt: number;
  requestBody: string | null;
  path: string;
}

const pendingRequests = new WeakMap<Request, PendingMeta>();

const inspectorMiddleware: Middleware = {
  async onRequest({ request }) {
    let requestBody: string | null = null;
    if (request.method !== "GET" && request.method !== "HEAD") {
      try {
        requestBody = prettyJsonText(await request.clone().text());
      } catch {
        requestBody = null;
      }
    }

    const parsedUrl = new URL(request.url);
    pendingRequests.set(request, {
      startedAt: performance.now(),
      requestBody,
      path: `${parsedUrl.pathname}${parsedUrl.search}`,
    });
    return request;
  },

  async onResponse({ request, response }) {
    const meta = pendingRequests.get(request);
    const parsedUrl = new URL(request.url);
    const durationMs = meta ? Math.max(1, Math.round(performance.now() - meta.startedAt)) : 0;

    let responseBody: string | null = null;
    if (response.status !== 204) {
      try {
        responseBody = prettyJsonText(await response.clone().text());
      } catch {
        responseBody = null;
      }
    }

    pushTrace({
      id: traceSeq++,
      timestamp: new Date().toLocaleTimeString("zh-CN", { hour12: false }),
      method: request.method,
      path: meta?.path ?? `${parsedUrl.pathname}${parsedUrl.search}`,
      status: response.status,
      durationMs,
      requestBody: meta?.requestBody ?? null,
      responseBody,
    });
    return response;
  },
};

export type BookstoreApiClient = ReturnType<typeof createClient<paths>>;

export function createBookstoreClient(baseUrl: string): BookstoreApiClient {
  const client = createClient<paths>({ baseUrl });
  client.use(inspectorMiddleware);
  return client;
}

export async function resolveRuntimeConfig(): Promise<DesktopRuntime> {
  if (window.bookstoreDesktop) {
    const info = await window.bookstoreDesktop.getRuntime();
    if (info) {
      return info;
    }
  }

  // Fallback for standalone browser preview mode (`npm run dev:web`).
  const fallbackUrl =
    (import.meta.env.VITE_API_BASE_URL as string | undefined) ?? "http://127.0.0.1:18080";
  const parsed = new URL(fallbackUrl);
  return {
    apiBaseUrl: fallbackUrl.replace(/\/$/, ""),
    port: Number(parsed.port || 18080),
    dataDir: "(external server)",
    serverBinary: "(external)",
    platform: "web",
  };
}

function translateServerError(code: string | undefined, message: string): string {
  const lower = message.toLowerCase();

  if (lower.includes("wrong password")) return "密码不正确，请重新输入";
  if (lower.includes("account doesn't exist") || lower.includes("user doesn't exist")) {
    return "账号不存在";
  }
  if (lower.includes("account already exists") || lower.includes("user already exists")) {
    return "该账号已存在，请更换其他账号";
  }
  if (lower.includes("currently logged in")) return "该账号当前在线，无法移除";
  if (lower.includes("privilege too low")) return "当前账号权限不足，无法执行此操作";
  if (lower.includes("insufficient stock")) return "库存不足，无法完成购买";
  if (lower.includes("book doesn't exist")) return "未找到对应的图书";
  if (lower.includes("isbn already exists")) return "该 ISBN 已被其他图书使用";
  if (lower.includes("no book selected")) return "请先选择要操作的图书";
  if (lower.includes("empty session stack") || lower.includes("empty account stack")) {
    return "当前尚未登录";
  }
  if (lower.includes("invalid name")) {
    return "书名格式不符合要求（1-60 个字符，支持汉字、可见 ASCII 及 · — （ ） ：，不含空格与英文双引号）";
  }
  if (lower.includes("invalid author")) {
    return "作者格式不符合要求（1-60 个字符，支持汉字、可见 ASCII 及 · — （ ） ：，不含空格与英文双引号）";
  }
  if (lower.includes("invalid keywords") || lower.includes("invalid keyword")) {
    return "主题标签格式不符合要求（总长 1-60 个字符，支持汉字、可见 ASCII 及 · — （ ） ：，不含空格、英文双引号或重复/空段）";
  }
  if (lower.includes("invalid isbn")) {
    return "ISBN 格式不符合要求（仅支持 1-20 位不含空格的可见 ASCII 字符）";
  }
  if (lower.includes("invalid userid")) {
    return "账号格式不符合要求（仅支持 1-30 位字母、数字或下划线）";
  }
  if (lower.includes("invalid password") || lower.includes("invalid newpassword") || lower.includes("invalid currentpassword")) {
    return "密码格式不符合要求（仅支持 1-30 位字母、数字或下划线）";
  }
  if (lower.includes("invalid username")) {
    return "昵称格式不符合要求（仅支持 1-30 位不含空格的可见 ASCII 字符）";
  }
  if (lower.includes("invalid total cost")) return "采购总价必须为正数（最多两位小数）";
  if (lower.includes("invalid nonnegative money")) return "金额格式不正确（需为非负数字，最多两位小数）";
  if (lower.includes("invalid quantity")) return "数量必须为正整数";
  if (lower.includes("count") && (lower.includes("exceed") || lower.includes("greater") || lower.includes("out of range") || lower.includes("too large") || lower.includes("invalid"))) {
    return "统计笔数超出历史交易总数或格式不正确";
  }
  if (code === "UNAUTHENTICATED") return "身份验证失败，请重新登录";
  if (code === "FORBIDDEN") return "当前账号权限不足";
  if (code === "NOT_FOUND") return "未找到目标记录";

  return message;
}

export function extractErrorMessage(error: unknown, fallback = "操作未能完成，请稍后重试"): string {
  if (error && typeof error === "object" && "error" in error) {
    const inner = (error as Partial<ErrorResponse>).error;
    if (inner?.message) {
      return translateServerError(inner.code, inner.message);
    }
  }
  if (error instanceof Error) {
    return error.message;
  }
  return fallback;
}

export function privilegeLabel(priv: Privilege): string {
  switch (priv) {
    case 7:
      return "店长";
    case 3:
      return "店员";
    case 1:
      return "会员";
    default:
      return "访客";
  }
}

export function privilegeBadgeClass(priv: Privilege): string {
  switch (priv) {
    case 7:
      return "bg-amber-50 text-amber-900 border-amber-300/80";
    case 3:
      return "bg-emerald-50 text-emerald-900 border-emerald-300/80";
    case 1:
      return "bg-sky-50 text-sky-900 border-sky-300/80";
    default:
      return "bg-stone-100 text-stone-600 border-stone-300/80";
  }
}

export function behaviorLabel(type: BehaviorType): string {
  switch (type) {
    case "SU":
      return "账号登录";
    case "LOGOUT":
      return "退出登录";
    case "REGISTER":
      return "新客注册";
    case "PASSWD":
      return "修改密码";
    case "USERADD":
      return "新增成员";
    case "DELETE":
      return "注销账号";
    case "SELECT":
      return "选定图书";
    case "MODIFY":
      return "编辑图书";
    case "IMPORT":
      return "采购入库";
    case "BUY":
      return "顾客购书";
  }
}

export function behaviorBadgeClass(type: BehaviorType): string {
  switch (type) {
    case "BUY":
      return "bg-emerald-50 text-emerald-800 border-emerald-200";
    case "IMPORT":
      return "bg-amber-50 text-amber-900 border-amber-200";
    case "MODIFY":
    case "SELECT":
      return "bg-indigo-50 text-indigo-800 border-indigo-200";
    case "USERADD":
    case "REGISTER":
      return "bg-teal-50 text-teal-800 border-teal-200";
    case "DELETE":
      return "bg-rose-50 text-rose-800 border-rose-200";
    case "PASSWD":
      return "bg-orange-50 text-orange-800 border-orange-200";
    default:
      return "bg-stone-100 text-stone-700 border-stone-200";
  }
}
