import {
  Activity,
  ArrowLeftRight,
  ChevronRight,
  LogOut,
  Power,
  Undo2,
} from "lucide-react";
import {
  privilegeBadgeClass,
  privilegeLabel,
  type SessionState,
} from "../api/client";

interface SessionHeaderProps {
  pageTitle: string;
  session: SessionState;
  inspectorOpen: boolean;
  traceCount: number;
  canQuitDesktop: boolean;
  onOpenSwitchAccount: () => void;
  onLogout: () => void;
  onToggleInspector: () => void;
  onQuitApp: () => void;
}

export function SessionHeader({
  pageTitle,
  session,
  inspectorOpen,
  traceCount,
  canQuitDesktop,
  onOpenSwitchAccount,
  onLogout,
  onToggleInspector,
  onQuitApp,
}: SessionHeaderProps) {
  const isStacked = session.depth > 1;

  return (
    <header className="sticky top-0 z-20 flex flex-wrap items-center justify-between gap-3 border-b border-[#E8E0CF] bg-[#FDFBF6] px-6 py-3 shadow-2xs">
      {/* Left: Page title & subtle account trail */}
      <div className="flex min-w-0 flex-wrap items-center gap-3">
        <h2 className="font-serif-display text-lg font-semibold tracking-wide text-[#132220]">
          {pageTitle}
        </h2>

        <span className="h-4 w-px bg-[#DFD6C3]" />

        <div className="flex flex-wrap items-center gap-1.5">
          <span
            className={`inline-flex items-center rounded-full border px-2.5 py-0.5 text-[11px] font-semibold ${privilegeBadgeClass(session.currentPrivilege)}`}
          >
            {privilegeLabel(session.currentPrivilege)}
          </span>

          {isStacked ? (
            <div className="flex items-center gap-1 rounded-full border border-[#E6DEC9] bg-[#F5EFE2] px-2.5 py-0.5 text-xs">
              {session.stack.map((frame, index) => {
                const isTop = index === session.stack.length - 1;
                return (
                  <div key={`${frame.userId}-${index}`} className="flex items-center gap-1">
                    {index > 0 && <ChevronRight className="h-3 w-3 text-stone-400" />}
                    <span
                      className={
                        isTop
                          ? "font-semibold text-[#132220]"
                          : "text-stone-500"
                      }
                    >
                      {frame.userId}
                    </span>
                  </div>
                );
              })}
            </div>
          ) : (
            session.currentUserId && (
              <span className="text-xs font-medium text-stone-700">{session.currentUserId}</span>
            )
          )}
        </div>
      </div>

      {/* Right: Account controls + HTTP Inspector */}
      <div className="flex items-center gap-2">
        <button
          type="button"
          onClick={onOpenSwitchAccount}
          className="inline-flex items-center gap-1.5 rounded-xl border border-[#DED5C3] bg-white px-3 py-1.5 text-xs font-medium text-[#1D302D] shadow-2xs transition hover:border-[#C99746] hover:bg-[#FAF6EC] active:scale-[0.97]"
        >
          <ArrowLeftRight className="h-3.5 w-3.5 text-[#A6782B]" />
          <span>切换账号</span>
        </button>

        <button
          type="button"
          onClick={onLogout}
          className="inline-flex items-center gap-1.5 rounded-xl border border-rose-200/90 bg-rose-50/70 px-3 py-1.5 text-xs font-medium text-rose-800 transition hover:bg-rose-100/80 active:scale-[0.97]"
        >
          {isStacked ? (
            <>
              <Undo2 className="h-3.5 w-3.5" />
              <span>返回上一账号</span>
            </>
          ) : (
            <>
              <LogOut className="h-3.5 w-3.5" />
              <span>退出登录</span>
            </>
          )}
        </button>

        <span className="mx-0.5 h-4 w-px bg-[#E3DAC8]" />

        <button
          type="button"
          onClick={onToggleInspector}
          className={`inline-flex items-center gap-1.5 rounded-xl border px-3 py-1.5 text-xs font-medium transition active:scale-[0.97] ${
            inspectorOpen
              ? "border-[#C99746] bg-[#132220] text-[#F2D492] shadow-sm"
              : "border-[#DED5C3] bg-white text-stone-700 hover:bg-[#FAF6EC]"
          }`}
          title="打开或收起 HTTP 交互监视器"
        >
          <span
            className={`h-1.5 w-1.5 rounded-full ${
              inspectorOpen ? "animate-pulse bg-emerald-400" : "bg-emerald-500"
            }`}
          />
          <Activity className="h-3.5 w-3.5" />
          <span>HTTP 监视器</span>
          {traceCount > 0 && (
            <span
              className={`rounded-full px-1.5 py-0.5 font-mono text-[10px] tabular-nums ${
                inspectorOpen
                  ? "bg-white/15 text-[#F5DFB0]"
                  : "bg-[#F2EBDC] text-stone-700"
              }`}
            >
              {traceCount}
            </span>
          )}
        </button>

        {canQuitDesktop && (
          <button
            type="button"
            onClick={onQuitApp}
            className="inline-flex h-8 w-8 items-center justify-center rounded-xl border border-[#DED5C3] bg-white text-stone-500 transition hover:border-rose-300 hover:bg-rose-50 hover:text-rose-700 active:scale-95"
            title="退出墨韵书局"
            aria-label="退出应用"
          >
            <Power className="h-3.5 w-3.5" />
          </button>
        )}
      </div>
    </header>
  );
}
