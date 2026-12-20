import {
  Activity,
  ArrowRight,
  BookOpen,
  BookOpenCheck,
  Eye,
  EyeOff,
  Feather,
  KeyRound,
  Loader2,
  RotateCcw,
  Sparkles,
  UserPlus,
} from "lucide-react";
import { FormEvent, useEffect, useRef, useState } from "react";
import {
  extractErrorMessage,
  type BookstoreApiClient,
  type SessionState,
} from "../api/client";
import {
  validatePassword,
  validateUserId,
  validateUsername,
} from "../utils/validation";

interface AuthPageProps {
  api: BookstoreApiClient;
  inspectorOpen: boolean;
  traceCount: number;
  onToggleInspector: () => void;
  onAuthenticated: (session: SessionState) => void;
  onNotify: (kind: "success" | "error" | "info", message: string) => void;
}

export function AuthPage({
  api,
  inspectorOpen,
  traceCount,
  onToggleInspector,
  onAuthenticated,
  onNotify,
}: AuthPageProps) {
  const [isOpen, setIsOpen] = useState(false);
  const [isEntering, setIsEntering] = useState(false);
  const [tab, setTab] = useState<"login" | "register">("login");
  const [flipState, setFlipState] = useState<"idle" | "forward" | "backward">("idle");
  const [shakeCount, setShakeCount] = useState(0);

  const [loginUserId, setLoginUserId] = useState("root");
  const [loginPassword, setLoginPassword] = useState("sjtu");
  const [showLoginPw, setShowLoginPw] = useState(false);

  const [regUserId, setRegUserId] = useState("");
  const [regPassword, setRegPassword] = useState("");
  const [regUsername, setRegUsername] = useState("");
  const [showRegPw, setShowRegPw] = useState(false);

  const [busy, setBusy] = useState(false);
  const timersRef = useRef<number[]>([]);

  useEffect(() => {
    let cancelled = false;
    let raf1 = 0;
    let raf2 = 0;

    // Wait for fonts + two rendered frames so GPU textures & CJK glyphs are already warm
    // before triggering the 3D cover rotation (prevents cold-start frame drops).
    const scheduleOpen = () => {
      raf1 = window.requestAnimationFrame(() => {
        raf2 = window.requestAnimationFrame(() => {
          const openTimer = window.setTimeout(() => {
            if (!cancelled) {
              setIsOpen(true);
            }
          }, 480);
          timersRef.current.push(openTimer);
        });
      });
    };

    if (document.fonts && document.fonts.ready) {
      void document.fonts.ready.then(() => {
        if (!cancelled) scheduleOpen();
      });
    } else {
      scheduleOpen();
    }

    return () => {
      cancelled = true;
      window.cancelAnimationFrame(raf1);
      window.cancelAnimationFrame(raf2);
      for (const id of timersRef.current) {
        window.clearTimeout(id);
      }
      timersRef.current = [];
    };
  }, []);

  const switchTab = (next: "login" | "register") => {
    if (next === tab) return;
    setFlipState(next === "register" ? "forward" : "backward");
    const swapTimer = window.setTimeout(() => {
      setTab(next);
    }, 240);
    const clearTimer = window.setTimeout(() => {
      setFlipState("idle");
    }, 750);
    timersRef.current.push(swapTimer, clearTimer);
  };

  const handleLogin = async (e: FormEvent) => {
    e.preventDefault();
    if (busy || isEntering) return;

    const uidErr = validateUserId(loginUserId, "账号");
    if (uidErr) {
      setShakeCount((c) => c + 1);
      onNotify("error", uidErr);
      return;
    }
    const pwErr = validatePassword(loginPassword, "密码");
    if (pwErr) {
      setShakeCount((c) => c + 1);
      onNotify("error", pwErr);
      return;
    }

    setBusy(true);
    try {
      const { data, error } = await api.POST("/api/v1/session/login", {
        body: {
          userId: loginUserId,
          password: loginPassword,
        },
      });
      if (error || !data) {
        setShakeCount((c) => c + 1);
        onNotify("error", extractErrorMessage(error, "账号或密码不正确，请重新输入"));
        setBusy(false);
        return;
      }

      setFlipState("forward");
      setIsEntering(true);
      onNotify("success", `欢迎光临墨韵书局，${data.currentUserId}`);

      const enterTimer = window.setTimeout(() => {
        onAuthenticated(data);
      }, 740);
      timersRef.current.push(enterTimer);
    } catch (err) {
      setShakeCount((c) => c + 1);
      onNotify("error", extractErrorMessage(err, "暂时无法连接服务，请稍后再试"));
      setBusy(false);
    }
  };

  const handleRegister = async (e: FormEvent) => {
    e.preventDefault();
    if (busy) return;

    const uidErr = validateUserId(regUserId, "账号");
    if (uidErr) {
      setShakeCount((c) => c + 1);
      onNotify("error", uidErr);
      return;
    }
    const nameErr = validateUsername(regUsername, "读者昵称");
    if (nameErr) {
      setShakeCount((c) => c + 1);
      onNotify("error", nameErr);
      return;
    }
    const pwErr = validatePassword(regPassword, "密码");
    if (pwErr) {
      setShakeCount((c) => c + 1);
      onNotify("error", pwErr);
      return;
    }

    setBusy(true);
    try {
      const { data, error } = await api.POST("/api/v1/accounts/register", {
        body: {
          userId: regUserId,
          password: regPassword,
          username: regUsername,
        },
      });
      if (error || !data) {
        setShakeCount((c) => c + 1);
        onNotify("error", extractErrorMessage(error, "注册未能完成，请检查填写内容"));
        return;
      }
      onNotify("success", `欢迎加入墨韵书局，请使用 ${data.userId} 登录`);
      setLoginUserId(data.userId);
      setLoginPassword("");
      setRegUserId("");
      setRegPassword("");
      setRegUsername("");
      switchTab("login");
    } catch (err) {
      setShakeCount((c) => c + 1);
      onNotify("error", extractErrorMessage(err, "暂时无法连接服务，请稍后再试"));
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="desk-backdrop relative flex flex-1 flex-col items-center justify-center overflow-hidden px-6 py-8">
      {/* Discreet corner toggle for HTTP Inspector */}
      <div className="absolute right-5 top-4 z-40 flex items-center gap-2">
        <button
          type="button"
          onClick={onToggleInspector}
          className={`inline-flex items-center gap-1.5 rounded-full border px-3.5 py-1.5 text-xs font-medium shadow-sm ${
            inspectorOpen
              ? "border-amber-500/60 bg-[#132220] text-amber-300"
              : "border-[#D7CBB6] bg-white/95 text-[#273B38] hover:border-[#C99746] hover:bg-white"
          }`}
        >
          <Activity className="h-3.5 w-3.5" />
          <span>HTTP 监视器</span>
          {traceCount > 0 && (
            <span
              className={`rounded-full px-1.5 py-0.5 font-mono text-[10px] tabular-nums ${
                inspectorOpen
                  ? "bg-white/15 text-[#F5DFB0]"
                  : "bg-[#EFE6D4] text-[#7A5418]"
              }`}
            >
              {traceCount}
            </span>
          )}
        </button>
      </div>

      {/* 3D Book Stage */}
      <div className="book-scene relative z-10 flex items-center justify-center">
        {/* GPU-only contact shadow beneath the book (zero blur filter) */}
        <div className={`book-desk-shadow ${isOpen ? "is-open" : ""}`} />

        <div className={`book-rig ${isOpen ? "is-open" : ""} ${isEntering ? "is-entering" : ""}`}>
          {/* Hanging crimson silk bookmark ribbon */}
          <div
            className="pointer-events-none absolute -bottom-11 left-12 z-0 h-14 w-6 rounded-b-sm bg-gradient-to-b from-[#9E3C28] via-[#B85038] to-[#8C3120] shadow-md"
            style={{
              clipPath: "polygon(0 0, 100% 0, 100% 100%, 50% 78%, 0 100%)",
            }}
          />

          {/* ==================== FRONT COVER (Hinged 3D leaf -> becomes Left Spread) ==================== */}
          <div className="book-front-cover">
            {/* Outer Leather Hardcover (Visible when closed) */}
            <button
              type="button"
              onClick={() => setIsOpen(true)}
              aria-label="展开书本封面"
              tabIndex={isOpen ? -1 : 0}
              className={`book-face book-face-outer no-spring no-ripple group flex cursor-pointer flex-col justify-between rounded-r-2xl rounded-l-[5px] border border-[#2D4843] bg-gradient-to-br from-[#1B332E] via-[#132220] to-[#0E1A18] p-8 text-left text-[#F5EBD6] focus:outline-none ${
                isOpen ? "pointer-events-none" : "pointer-events-auto"
              }`}
            >
              {/* Spine crease groove */}
              <div className="pointer-events-none absolute inset-y-0 left-0 w-7 bg-gradient-to-r from-black/45 via-white/5 to-transparent" />
              <div className="pointer-events-none absolute inset-y-3 left-6 w-px bg-amber-300/20" />
              {/* Subtle static metallic diagonal sheen */}
              <div className="pointer-events-none absolute inset-0 bg-gradient-to-tr from-transparent via-amber-200/[0.06] to-amber-100/[0.11]" />

              {/* Embossed outer double gold frame */}
              <div className="pointer-events-none absolute inset-4 rounded-r-xl rounded-l-[2px] border border-[#C99746]/45" />
              <div className="pointer-events-none absolute inset-5.5 rounded-r-lg border border-[#C99746]/20" />

              {/* Top gilded stamp */}
              <div className="relative z-10 flex items-center justify-between pl-4">
                <span className="font-mono text-[10px] tracking-[0.28em] text-[#D7B26B]/85 uppercase">
                  Folio · Vol. I
                </span>
                <Sparkles className="h-4 w-4 text-[#D7B26B]/85 transition-transform duration-300 group-hover:rotate-12 group-hover:scale-110" />
              </div>

              {/* Center embossed crest & title */}
              <div className="relative z-10 flex flex-col items-center pl-3 text-center">
                <div className="flex h-20 w-20 items-center justify-center rounded-full border border-[#D4A553]/60 bg-gradient-to-b from-[#233E39] to-[#132220]">
                  <BookOpen className="h-9 w-9 text-[#E7C782]" strokeWidth={1.5} />
                </div>

                <h1 className="font-serif-display mt-7 text-4xl font-semibold tracking-[0.22em] text-[#F5DFB0]">
                  墨韵书局
                </h1>
                <div className="mt-2.5 flex items-center gap-3 text-[11px] tracking-[0.3em] text-[#C9A664]/80 uppercase">
                  <span className="h-px w-7 bg-[#C99746]/45" />
                  <span>Folio Bookstore</span>
                  <span className="h-px w-7 bg-[#C99746]/45" />
                </div>

                <p className="mt-6 max-w-[240px] text-xs leading-relaxed text-[#D8CFC0]/75">
                  于纸墨清香之间，邂逅下一本值得珍藏的好书
                </p>
              </div>

              {/* Bottom cue */}
              <div className="relative z-10 flex items-center justify-center gap-2 pl-3 text-xs tracking-widest text-[#E5C687]/90">
                <span className="inline-block h-1.5 w-1.5 rounded-full bg-[#E5C687]" />
                <span>轻触封面 · 展卷入馆</span>
              </div>
            </button>

            {/* Inner Frontispiece Page (Left spread when book is open) */}
            <div className="book-face book-face-inner paper-surface flex flex-col justify-between rounded-l-2xl rounded-r-[3px] border border-[#DDD2BC] p-8 text-[#162422]">
              {/* Realistic stacked paper edge on the left */}
              <div className="pointer-events-none absolute inset-y-2 left-0 w-2 bg-gradient-to-r from-[#D5C9B2] via-[#ECE4D3] to-transparent" />
              {/* Center spine gutter shadow on the right */}
              <div className="pointer-events-none absolute inset-y-0 right-0 w-10 bg-gradient-to-l from-[#132220]/14 via-[#132220]/4 to-transparent" />
              {/* Decorative hairline gold frame */}
              <div className="pointer-events-none absolute inset-4.5 rounded-l-xl border border-[#C99746]/30" />

              {/* Top brand mark */}
              <div className="relative z-10 flex items-center justify-between">
                <div className="flex items-center gap-2.5">
                  <div className="flex h-8 w-8 items-center justify-center rounded-lg bg-[#132220] text-[#E7C782] shadow-sm">
                    <BookOpen className="h-4 w-4" />
                  </div>
                  <div>
                    <div className="font-serif-display text-sm font-semibold tracking-wider text-[#132220]">
                      墨韵书局
                    </div>
                    <div className="text-[10px] tracking-[0.2em] text-stone-500 uppercase">
                      Folio Bookstore
                    </div>
                  </div>
                </div>

                <button
                  type="button"
                  onClick={() => setIsOpen(false)}
                  className="inline-flex items-center gap-1 rounded-full border border-[#DDD2BC] bg-white px-2.5 py-1 text-[11px] text-stone-600 hover:border-[#C99746] hover:text-[#132220]"
                  title="合上书本封面"
                >
                  <RotateCcw className="h-3 w-3" />
                  合卷
                </button>
              </div>

              {/* Center literary illustration & quote */}
              <div className="relative z-10 my-auto flex flex-col items-center px-3 text-center">
                <div className="mb-5 flex h-16 w-16 items-center justify-center rounded-2xl border border-[#DFD1B5] bg-gradient-to-br from-[#FFFDF8] to-[#F3E9D4]">
                  <Feather className="h-7 w-7 text-[#9B6B24]" strokeWidth={1.6} />
                </div>

                <blockquote className="font-serif-display text-xl leading-relaxed tracking-wide text-[#172825]">
                  「书卷多情似故人，
                  <br />
                  晨昏忧乐每相亲。」
                </blockquote>

                <div className="my-5 flex items-center gap-2 text-[#B98B3E]">
                  <span className="h-px w-8 bg-[#D4A553]/50" />
                  <span className="text-[11px] tracking-[0.25em]">典藏 · 雅集</span>
                  <span className="h-px w-8 bg-[#D4A553]/50" />
                </div>

                <div className="grid w-full grid-cols-3 gap-2 pt-1 text-center">
                  <div className="rounded-xl border border-[#E6DCC8] bg-white/75 px-2 py-2.5">
                    <div className="font-serif-display text-sm font-semibold text-[#132220]">
                      选书
                    </div>
                    <div className="mt-0.5 text-[10px] text-stone-500">精选馆藏</div>
                  </div>
                  <div className="rounded-xl border border-[#E6DCC8] bg-white/75 px-2 py-2.5">
                    <div className="font-serif-display text-sm font-semibold text-[#132220]">
                      雅购
                    </div>
                    <div className="mt-0.5 text-[10px] text-stone-500">瞬时下单</div>
                  </div>
                  <div className="rounded-xl border border-[#E6DCC8] bg-white/75 px-2 py-2.5">
                    <div className="font-serif-display text-sm font-semibold text-[#132220]">
                      司账
                    </div>
                    <div className="mt-0.5 text-[10px] text-stone-500">清晰经营</div>
                  </div>
                </div>
              </div>

              {/* Bottom ink seal */}
              <div className="relative z-10 flex items-center justify-between pt-2 text-[11px] text-stone-500">
                <span>静候君来 · 每日营业</span>
                <span className="font-serif-display rounded border border-[#B85038]/55 px-1.5 py-0.5 text-[10px] tracking-widest text-[#B85038]">
                  墨韵印
                </span>
              </div>
            </div>
          </div>

          {/* ==================== RIGHT SPREAD (Flat 2D Form Page — 100% crisp & clickable) ==================== */}
          <div className="book-right-spread paper-surface flex flex-col justify-between rounded-r-2xl rounded-l-[3px] border border-[#DDD2BC] p-8">
            {/* Center spine gutter shadow on the left */}
            <div className="pointer-events-none absolute inset-y-0 left-0 w-10 bg-gradient-to-r from-[#132220]/14 via-[#132220]/4 to-transparent" />
            {/* Realistic stacked paper edge on the right */}
            <div className="pointer-events-none absolute inset-y-2 right-0 w-2.5 bg-gradient-to-l from-[#D1C4AB] via-[#EAE1CF] to-transparent" />
            {/* Hairline frame */}
            <div className="pointer-events-none absolute inset-4.5 rounded-r-xl border border-[#C99746]/25" />

            {/* Top Tab Switcher with spring-sliding active pill */}
            <div className="relative z-10">
              <div className="relative grid grid-cols-2 rounded-xl border border-[#E5DAC5] bg-[#EFE8D8] p-1">
                <div
                  aria-hidden="true"
                  className="spring-slider pointer-events-none absolute inset-y-1 left-1 w-[calc(50%-4px)] rounded-lg bg-[#132220] shadow-sm"
                  style={{
                    transform: `translate3d(${tab === "register" ? "100%" : "0%"}, 0, 0)`,
                  }}
                />
                <button
                  type="button"
                  onClick={() => switchTab("login")}
                  className={`relative z-10 flex items-center justify-center gap-1.5 rounded-lg py-2 text-xs font-semibold ${
                    tab === "login" ? "text-[#F5DFB0]" : "text-stone-600 hover:text-[#132220]"
                  }`}
                >
                  <KeyRound className="h-3.5 w-3.5" />
                  会员登录
                </button>
                <button
                  type="button"
                  onClick={() => switchTab("register")}
                  className={`relative z-10 flex items-center justify-center gap-1.5 rounded-lg py-2 text-xs font-semibold ${
                    tab === "register" ? "text-[#F5DFB0]" : "text-stone-600 hover:text-[#132220]"
                  }`}
                >
                  <UserPlus className="h-3.5 w-3.5" />
                  新客注册
                </button>
              </div>
            </div>

            {/* Form Body (shakes gently on error) */}
            <div
              key={shakeCount}
              className={`relative z-10 my-auto py-3 ${shakeCount > 0 ? "animate-shake" : ""}`}
            >
              {tab === "login" ? (
                <form onSubmit={handleLogin} className="space-y-4">
                  <div className="mb-2">
                    <h2 className="font-serif-display text-2xl font-semibold text-[#132220]">
                      欢迎归来
                    </h2>
                  </div>

                  <div>
                    <label className="mb-1.5 block text-xs font-medium text-stone-700">
                      账号
                    </label>
                    <input
                      type="text"
                      required
                      autoComplete="username"
                      value={loginUserId}
                      onChange={(e) => setLoginUserId(e.target.value)}
                      placeholder="请输入账号"
                      className="w-full rounded-xl border border-[#DBD0BC] bg-white px-3.5 py-2.5 text-sm text-[#132220] shadow-xs placeholder:text-stone-400 focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/25 focus:outline-none"
                    />
                  </div>

                  <div>
                    <label className="mb-1.5 block text-xs font-medium text-stone-700">
                      密码
                    </label>
                    <div className="relative">
                      <input
                        type={showLoginPw ? "text" : "password"}
                        required
                        autoComplete="current-password"
                        value={loginPassword}
                        onChange={(e) => setLoginPassword(e.target.value)}
                        placeholder="请输入密码"
                        className="w-full rounded-xl border border-[#DBD0BC] bg-white py-2.5 pl-3.5 pr-10 text-sm text-[#132220] shadow-xs placeholder:text-stone-400 focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/25 focus:outline-none"
                      />
                      <button
                        type="button"
                        onClick={() => setShowLoginPw((v) => !v)}
                        className="no-spring absolute right-2 top-1/2 -translate-y-1/2 rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
                        aria-label={showLoginPw ? "隐藏密码" : "显示密码"}
                      >
                        {showLoginPw ? (
                          <EyeOff className="h-4 w-4" />
                        ) : (
                          <Eye className="h-4 w-4" />
                        )}
                      </button>
                    </div>
                  </div>

                  <button
                    type="submit"
                    disabled={busy || isEntering}
                    className="group relative mt-2 flex w-full items-center justify-center gap-2 rounded-xl bg-gradient-to-r from-[#132220] via-[#1D3530] to-[#132220] py-3 text-sm font-semibold text-[#F6E2B8] shadow-lg shadow-[#132220]/20 hover:shadow-xl hover:brightness-110 disabled:opacity-60"
                  >
                    {isEntering ? (
                      <>
                        <BookOpenCheck className="h-4 w-4 animate-bounce" />
                        <span>正在步入书局...</span>
                      </>
                    ) : busy ? (
                      <>
                        <Loader2 className="h-4 w-4 animate-spin" />
                        <span>正在验证身份...</span>
                      </>
                    ) : (
                      <>
                        <span>展卷进入书局</span>
                        <ArrowRight className="h-4 w-4 transition-transform duration-300 group-hover:translate-x-1" />
                      </>
                    )}
                  </button>
                </form>
              ) : (
                <form onSubmit={handleRegister} className="space-y-3.5">
                  <div className="mb-2">
                    <h2 className="font-serif-display text-2xl font-semibold text-[#132220]">
                      加入墨韵会员
                    </h2>
                  </div>

                  <div>
                    <label className="mb-1 block text-xs font-medium text-stone-700">
                      设置账号
                    </label>
                    <input
                      type="text"
                      required
                      value={regUserId}
                      onChange={(e) => setRegUserId(e.target.value)}
                      placeholder="字母、数字或下划线"
                      className="w-full rounded-xl border border-[#DBD0BC] bg-white px-3.5 py-2 text-sm text-[#132220] placeholder:text-stone-400 focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/25 focus:outline-none"
                    />
                  </div>

                  <div>
                    <label className="mb-1 block text-xs font-medium text-stone-700">
                      读者昵称
                    </label>
                    <input
                      type="text"
                      required
                      value={regUsername}
                      onChange={(e) => setRegUsername(e.target.value)}
                      placeholder="例如：Alice（英文、数字或符号）"
                      className="w-full rounded-xl border border-[#DBD0BC] bg-white px-3.5 py-2 text-sm text-[#132220] placeholder:text-stone-400 focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/25 focus:outline-none"
                    />
                  </div>

                  <div>
                    <label className="mb-1 block text-xs font-medium text-stone-700">
                      登录密码
                    </label>
                    <div className="relative">
                      <input
                        type={showRegPw ? "text" : "password"}
                        required
                        value={regPassword}
                        onChange={(e) => setRegPassword(e.target.value)}
                        placeholder="字母、数字或下划线"
                        className="w-full rounded-xl border border-[#DBD0BC] bg-white py-2 pl-3.5 pr-10 text-sm text-[#132220] placeholder:text-stone-400 focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/25 focus:outline-none"
                      />
                      <button
                        type="button"
                        onClick={() => setShowRegPw((v) => !v)}
                        className="no-spring absolute right-2 top-1/2 -translate-y-1/2 rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
                        aria-label={showRegPw ? "隐藏密码" : "显示密码"}
                      >
                        {showRegPw ? (
                          <EyeOff className="h-4 w-4" />
                        ) : (
                          <Eye className="h-4 w-4" />
                        )}
                      </button>
                    </div>
                  </div>

                  <button
                    type="submit"
                    disabled={busy}
                    className="group mt-1 flex w-full items-center justify-center gap-2 rounded-xl bg-gradient-to-r from-[#A67428] via-[#C18B37] to-[#A67428] py-2.5 text-sm font-semibold text-white shadow-md shadow-amber-900/15 hover:shadow-lg hover:brightness-105 disabled:opacity-60"
                  >
                    {busy ? (
                      <>
                        <Loader2 className="h-4 w-4 animate-spin" />
                        <span>正在创建账号...</span>
                      </>
                    ) : (
                      <>
                        <span>完成注册</span>
                        <ArrowRight className="h-4 w-4 transition-transform duration-300 group-hover:translate-x-1" />
                      </>
                    )}
                  </button>
                </form>
              )}
            </div>

            {/* Bottom page folio number */}
            <div className="relative z-10 flex items-center justify-between text-[11px] text-stone-400">
              <span>{tab === "login" ? "第 01 页 · 入馆" : "第 02 页 · 登记"}</span>
              <span className="font-serif-display tracking-widest text-[#B5893D]">FOLIO</span>
            </div>

            {/* 3D Animated Turning Paper Leaf Overlay (plays on tab switch & login success) */}
            {flipState !== "idle" && (
              <div
                key={`${flipState}-${tab}-${isEntering}`}
                className={
                  flipState === "forward"
                    ? "book-page-turn-leaf rounded-r-xl border border-[#DFD2BA] bg-gradient-to-r from-[#ECE2CE] via-[#FBF7EE] to-[#F3EAD8]"
                    : "book-page-turn-leaf-reverse rounded-r-xl border border-[#DFD2BA] bg-gradient-to-r from-[#ECE2CE] via-[#FBF7EE] to-[#F3EAD8]"
                }
              />
            )}
          </div>
        </div>
      </div>
    </div>
  );
}
