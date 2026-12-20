import {
  BarChart3,
  BookOpen,
  ClipboardList,
  Library,
  Sparkles,
  Users,
} from "lucide-react";
import { useCallback, useEffect, useState } from "react";
import {
  createBookstoreClient,
  extractErrorMessage,
  privilegeLabel,
  resolveRuntimeConfig,
  subscribeApiTraces,
  type BookstoreApiClient,
  type SessionState,
} from "./api/client";
import { HttpInspector } from "./components/HttpInspector";
import { LoginModal } from "./components/LoginModal";
import { SessionHeader } from "./components/SessionHeader";
import { ToastStack, type ToastItem } from "./components/ToastStack";
import type { DesktopRuntime } from "./env";
import { AccountsPage } from "./pages/AccountsPage";
import { AuditPage } from "./pages/AuditPage";
import { AuthPage } from "./pages/AuthPage";
import { BooksPage } from "./pages/BooksPage";
import { FinancePage } from "./pages/FinancePage";

type NavPage = "books" | "accounts" | "finance" | "audit";

const PAGE_TITLES: Record<NavPage, string> = {
  books: "馆藏目录",
  accounts: "成员与权限",
  finance: "财务看板",
  audit: "运营动态",
};

const EMPTY_SESSION: SessionState = {
  isAuthenticated: false,
  currentUserId: null,
  currentPrivilege: 0,
  selectedIsbn: null,
  depth: 0,
  stack: [],
};

let toastSeq = 1;

export function App() {
  const [runtime, setRuntime] = useState<DesktopRuntime | null>(null);
  const [api, setApi] = useState<BookstoreApiClient | null>(null);
  const [session, setSession] = useState<SessionState>(EMPTY_SESSION);
  const [bootError, setBootError] = useState<string | null>(null);

  const [activePage, setActivePage] = useState<NavPage>("books");
  const [switchAccountOpen, setSwitchAccountOpen] = useState(false);
  const [inspectorOpen, setInspectorOpen] = useState(false);
  const [traceCount, setTraceCount] = useState(0);
  const [toasts, setToasts] = useState<ToastItem[]>([]);

  useEffect(() => {
    return subscribeApiTraces((entries) => setTraceCount(entries.length));
  }, []);

  const notify = useCallback((kind: ToastItem["kind"], message: string) => {
    const id = toastSeq++;
    setToasts((prev) => [...prev, { id, kind, message }]);
    window.setTimeout(() => {
      setToasts((prev) => prev.filter((t) => t.id !== id));
    }, 4500);
  }, []);

  const dismissToast = useCallback((id: number) => {
    setToasts((prev) => prev.filter((t) => t.id !== id));
  }, []);

  useEffect(() => {
    let cancelled = false;

    async function bootstrap() {
      try {
        const cfg = await resolveRuntimeConfig();
        const client = createBookstoreClient(cfg.apiBaseUrl);

        const health = await client.GET("/api/v1/system/health");
        if (!health.data) {
          throw new Error("服务尚未就绪，请稍后重新启动应用");
        }

        const sessRes = await client.GET("/api/v1/session");
        if (!cancelled) {
          setRuntime(cfg);
          setApi(client);
          setSession(sessRes.data ?? EMPTY_SESSION);
        }
      } catch (err) {
        if (!cancelled) {
          setBootError(err instanceof Error ? err.message : String(err));
        }
      }
    }

    void bootstrap();
    return () => {
      cancelled = true;
    };
  }, []);

  useEffect(() => {
    if (session.currentPrivilege < 7 && (activePage === "finance" || activePage === "audit")) {
      setActivePage("books");
    }
  }, [session.currentPrivilege, activePage]);

  const handleSwitchAccount = async (userId: string, password?: string) => {
    if (!api) return;
    const { data, error } = await api.POST("/api/v1/session/login", {
      body: {
        userId,
        ...(password !== undefined ? { password } : {}),
      },
    });
    if (error || !data) {
      notify("error", extractErrorMessage(error, "切换账号失败，请核对信息"));
      throw new Error("switch account failed");
    }
    setSession(data);
    notify("success", `已切换至 ${data.currentUserId}（${privilegeLabel(data.currentPrivilege)}）`);
  };

  const handleLogout = async () => {
    if (!api) return;
    const { data, error } = await api.POST("/api/v1/session/logout");
    if (error || !data) {
      notify("error", extractErrorMessage(error, "退出登录失败"));
      return;
    }
    setSession(data);
    if (data.isAuthenticated) {
      notify("info", `已返回账号 ${data.currentUserId}`);
    } else {
      notify("info", "已安全退出，期待再次光临");
    }
  };

  const handleQuitApp = () => {
    if (window.bookstoreDesktop) {
      void window.bookstoreDesktop.quitApp();
    }
  };

  if (bootError) {
    return (
      <div className="desk-backdrop flex min-h-screen items-center justify-center p-6">
        <div className="animate-modal-card max-w-md rounded-2xl border border-rose-200 bg-white/95 p-7 text-center shadow-2xl">
          <div className="mx-auto mb-4 flex h-12 w-12 items-center justify-center rounded-2xl bg-rose-50 text-rose-600">
            <BookOpen className="h-6 w-6" />
          </div>
          <h1 className="font-serif-display text-xl font-semibold text-[#132220]">
            书局服务暂未就绪
          </h1>
          <p className="mt-2 text-sm text-stone-600">{bootError}</p>
        </div>
      </div>
    );
  }

  if (!api || !runtime) {
    return (
      <div className="desk-backdrop flex min-h-screen flex-col items-center justify-center gap-3 text-stone-600">
        <div className="flex h-14 w-14 animate-pulse items-center justify-center rounded-2xl bg-[#132220] text-[#E7C782] shadow-lg">
          <BookOpen className="h-7 w-7" />
        </div>
        <p className="font-serif-display text-sm tracking-widest text-[#2C3E3A]">
          正在开启墨韵书局...
        </p>
      </div>
    );
  }

  // Full-stage 3D Opening Book experience before authentication
  if (!session.isAuthenticated) {
    return (
      <div className="flex h-screen flex-col overflow-hidden">
        <AuthPage
          api={api}
          inspectorOpen={inspectorOpen}
          traceCount={traceCount}
          onToggleInspector={() => setInspectorOpen((v) => !v)}
          onAuthenticated={(next) => {
            setSession(next);
            setActivePage("books");
          }}
          onNotify={notify}
        />

        <HttpInspector
          open={inspectorOpen}
          floating
          apiBaseUrl={runtime.apiBaseUrl}
          onClose={() => setInspectorOpen(false)}
        />

        <ToastStack toasts={toasts} onDismiss={dismissToast} />
      </div>
    );
  }

  const navItems: {
    id: NavPage;
    label: string;
    minPrivilege: number;
    icon: typeof BookOpen;
  }[] = [
    { id: "books", label: "馆藏目录", minPrivilege: 1, icon: Library },
    { id: "accounts", label: "成员与权限", minPrivilege: 1, icon: Users },
    { id: "finance", label: "财务看板", minPrivilege: 7, icon: BarChart3 },
    { id: "audit", label: "运营动态", minPrivilege: 7, icon: ClipboardList },
  ];

  const visibleNavItems = navItems.filter((item) => session.currentPrivilege >= item.minPrivilege);
  const activeNavIndex = Math.max(
    0,
    visibleNavItems.findIndex((item) => item.id === activePage),
  );
  const userInitial = (session.currentUserId ?? "U").slice(0, 1).toUpperCase();

  return (
    <div className="animate-workspace-enter flex h-screen overflow-hidden bg-[#F9F5EC]">
      {/* Evergreen Editorial Sidebar */}
      <aside className="flex w-60 shrink-0 flex-col justify-between bg-gradient-to-b from-[#162825] via-[#132220] to-[#0E1917] px-4 py-5 text-stone-200 shadow-xl">
        <div>
          {/* Brand Crest */}
          <div className="mb-7 flex items-center gap-3 px-2">
            <div className="flex h-10 w-10 items-center justify-center rounded-xl border border-[#C99746]/45 bg-[#1D3430] text-[#E7C782]">
              <BookOpen className="h-5 w-5" strokeWidth={1.7} />
            </div>
            <div>
              <div className="font-serif-display text-base font-semibold tracking-wider text-[#F6E3BC]">
                墨韵书局
              </div>
              <div className="text-[10px] tracking-[0.22em] text-[#A89B82] uppercase">
                Folio Bookstore
              </div>
            </div>
          </div>

          {/* Navigation with spring-sliding active pill */}
          <nav className="relative flex flex-col gap-1.5">
            <div
              aria-hidden="true"
              className="spring-slider pointer-events-none absolute inset-x-0 top-0 h-11 rounded-xl bg-gradient-to-r from-[#C99746]/25 to-[#C99746]/8 shadow-xs"
              style={{ transform: `translate3d(0, ${activeNavIndex * 50}px, 0)` }}
            >
              <span className="absolute left-0 top-2 bottom-2 w-1 rounded-r-full bg-[#E2B765]" />
            </div>

            {visibleNavItems.map((item) => {
              const Icon = item.icon;
              const active = activePage === item.id;
              return (
                <button
                  key={item.id}
                  type="button"
                  onClick={() => setActivePage(item.id)}
                  className={`group relative z-10 flex h-11 w-full items-center gap-3 rounded-xl px-3.5 text-left ${
                    active ? "text-[#F6DFB0]" : "text-stone-300/85 hover:bg-white/5 hover:text-white"
                  }`}
                >
                  <Icon
                    className={`h-4 w-4 shrink-0 transition-transform duration-200 group-hover:scale-110 ${
                      active ? "text-[#E7C782]" : "text-stone-400 group-hover:text-stone-200"
                    }`}
                  />
                  <span className="text-sm font-medium">{item.label}</span>
                </button>
              );
            })}
          </nav>
        </div>

        {/* Bottom Current Member Card */}
        <div className="rounded-2xl border border-white/10 bg-white/8 p-3.5">
          <div className="flex items-center gap-3">
            <div className="flex h-9 w-9 shrink-0 items-center justify-center rounded-full border border-[#D4A553]/50 bg-gradient-to-br from-[#27443E] to-[#142522] font-serif-display text-sm font-bold text-[#F3D89A]">
              {userInitial}
            </div>
            <div className="min-w-0 flex-1">
              <div className="truncate text-sm font-semibold text-white">
                {session.currentUserId}
              </div>
              <div className="mt-0.5 flex items-center gap-1 text-[11px] text-[#D7BE8B]">
                <Sparkles className="h-3 w-3" />
                <span>{privilegeLabel(session.currentPrivilege)}</span>
              </div>
            </div>
          </div>
        </div>
      </aside>

      {/* Main Content Area */}
      <div className="flex min-w-0 flex-1 flex-col overflow-hidden">
        <SessionHeader
          pageTitle={PAGE_TITLES[activePage]}
          session={session}
          inspectorOpen={inspectorOpen}
          traceCount={traceCount}
          canQuitDesktop={Boolean(window.bookstoreDesktop)}
          onOpenSwitchAccount={() => setSwitchAccountOpen(true)}
          onLogout={() => void handleLogout()}
          onToggleInspector={() => setInspectorOpen((v) => !v)}
          onQuitApp={handleQuitApp}
        />

        <div className="flex min-h-0 flex-1 overflow-hidden">
          <main className="paper-surface flex-1 overflow-y-auto">
            <div key={activePage} className="animate-fade-up mx-auto w-full max-w-6xl p-6 lg:p-7">
              {activePage === "books" && (
                <BooksPage
                  api={api}
                  session={session}
                  onSessionChange={setSession}
                  onNotify={notify}
                />
              )}
              {activePage === "accounts" && (
                <AccountsPage api={api} session={session} onNotify={notify} />
              )}
              {activePage === "finance" && <FinancePage api={api} onNotify={notify} />}
              {activePage === "audit" && <AuditPage api={api} onNotify={notify} />}
            </div>
          </main>

          <HttpInspector
            open={inspectorOpen}
            apiBaseUrl={runtime.apiBaseUrl}
            onClose={() => setInspectorOpen(false)}
          />
        </div>
      </div>

      <LoginModal
        open={switchAccountOpen}
        currentPrivilege={session.currentPrivilege}
        onClose={() => setSwitchAccountOpen(false)}
        onSubmit={handleSwitchAccount}
      />

      <ToastStack toasts={toasts} onDismiss={dismissToast} />
    </div>
  );
}
