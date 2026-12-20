import {
  ArrowDownRight,
  ArrowUpRight,
  Calculator,
  Receipt,
  RefreshCw,
  TrendingUp,
} from "lucide-react";
import { FormEvent, useCallback, useEffect, useState } from "react";
import {
  extractErrorMessage,
  type BookstoreApiClient,
  type FinanceReport,
  type FinanceSummary,
} from "../api/client";
import { parseStrictNonNegativeInt32 } from "../utils/validation";

interface FinancePageProps {
  api: BookstoreApiClient;
  onNotify: (kind: "success" | "error" | "info", message: string) => void;
}

function useAnimatedNumber(target: number, durationMs = 950): number {
  const [display, setDisplay] = useState(target);

  useEffect(() => {
    const startVal = display;
    const delta = target - startVal;
    if (delta === 0) return;

    let frameId = 0;
    const startTime = performance.now();

    const tick = (now: number) => {
      const progress = Math.min(1, (now - startTime) / durationMs);
      const eased = 1 - Math.pow(1 - progress, 3);
      setDisplay(Math.round(startVal + delta * eased));
      if (progress < 1) {
        frameId = window.requestAnimationFrame(tick);
      }
    };

    frameId = window.requestAnimationFrame(tick);
    return () => window.cancelAnimationFrame(frameId);
    // Intentionally animate from current displayed value whenever target changes.
  }, [target, durationMs]); // eslint-disable-line react-hooks/exhaustive-deps

  return display;
}

function formatCents(cents: number): string {
  const abs = Math.abs(cents);
  const formatted = (abs / 100).toFixed(2);
  return cents < 0 ? `-${formatted}` : formatted;
}

export function FinancePage({ api, onNotify }: FinancePageProps) {
  const [report, setReport] = useState<FinanceReport | null>(null);
  const [summary, setSummary] = useState<FinanceSummary | null>(null);
  const [countInput, setCountInput] = useState("");
  const [loading, setLoading] = useState(false);

  const loadReport = useCallback(async () => {
    setLoading(true);
    try {
      const [repRes, sumRes] = await Promise.all([
        api.GET("/api/v1/finance/report"),
        api.GET("/api/v1/finance/summary"),
      ]);
      if (repRes.error || !repRes.data) {
        onNotify("error", extractErrorMessage(repRes.error, "获取财务报表失败"));
        return;
      }
      setReport(repRes.data);
      if (sumRes.data) {
        setSummary(sumRes.data);
      }
    } finally {
      setLoading(false);
    }
  }, [api, onNotify]);

  useEffect(() => {
    void loadReport();
  }, [loadReport]);

  const querySummary = async (raw: string) => {
    let query: { count: number } | undefined;
    if (raw.length > 0) {
      const parsed = parseStrictNonNegativeInt32(raw, "统计笔数");
      if (parsed.error !== null) {
        onNotify("error", parsed.error);
        return;
      }
      if (report && parsed.value > report.totalRecordCount) {
        onNotify("error", `统计笔数不能超过历史交易总数（当前共 ${report.totalRecordCount} 笔）`);
        return;
      }
      query = { count: parsed.value };
    }

    const { data, error } = await api.GET("/api/v1/finance/summary", {
      params: query ? { query } : {},
    });
    if (error || !data) {
      onNotify("error", extractErrorMessage(error, "查询交易汇总失败"));
      return;
    }
    setSummary(data);
  };

  const handleSummarySubmit = (e: FormEvent) => {
    e.preventDefault();
    void querySummary(countInput);
  };

  const animIncome = useAnimatedNumber(report?.totalIncomeCents ?? 0);
  const animCost = useAnimatedNumber(report?.totalCostCents ?? 0);
  const animProfit = useAnimatedNumber(report?.netProfitCents ?? 0);
  const animCount = useAnimatedNumber(report?.totalRecordCount ?? 0);

  const totalFlow = (report?.totalIncomeCents ?? 0) + (report?.totalCostCents ?? 0);
  const incomeShare = totalFlow > 0 ? Math.round(((report?.totalIncomeCents ?? 0) / totalFlow) * 100) : 0;
  const costShare = totalFlow > 0 ? 100 - incomeShare : 0;

  const maxBar = Math.max(report?.totalIncomeCents ?? 0, report?.totalCostCents ?? 0, 1);
  const incomeBarPct = report ? Math.round((report.totalIncomeCents / maxBar) * 100) : 0;
  const costBarPct = report ? Math.round((report.totalCostCents / maxBar) * 100) : 0;

  // SVG Donut ring geometry
  const ringRadius = 46;
  const ringCircumference = 2 * Math.PI * ringRadius;
  const incomeStroke = (incomeShare / 100) * ringCircumference;

  return (
    <div className="space-y-6">
      {/* Header */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <h1 className="font-serif-display text-2xl font-semibold text-[#132220]">
          门店财务看板
        </h1>
        <button
          type="button"
          onClick={() => void loadReport()}
          className="inline-flex items-center gap-1.5 rounded-xl border border-[#DDD3BE] bg-white px-3.5 py-2 text-xs font-medium text-stone-700 shadow-2xs transition hover:bg-[#FAF6EC] active:scale-95"
        >
          <RefreshCw className={`h-3.5 w-3.5 ${loading ? "animate-spin" : ""}`} />
          刷新数据
        </button>
      </div>

      {/* Animated KPI Cards */}
      <div className="grid gap-4 sm:grid-cols-2 xl:grid-cols-4">
        <div
          style={{ animationDelay: "0ms" }}
          className="animate-fade-up rounded-2xl border border-[#E6DEC9] bg-white/95 p-5 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)] transition hover:-translate-y-0.5"
        >
          <div className="flex items-center justify-between text-xs text-stone-500">
            <span>累计售书收入</span>
            <span className="flex h-7 w-7 items-center justify-center rounded-lg bg-emerald-50 text-emerald-600">
              <ArrowUpRight className="h-4 w-4" />
            </span>
          </div>
          <div className="mt-3 font-mono text-2xl font-bold tabular-nums text-emerald-700">
            +¥{formatCents(animIncome)}
          </div>
        </div>

        <div
          style={{ animationDelay: "60ms" }}
          className="animate-fade-up rounded-2xl border border-[#E6DEC9] bg-white/95 p-5 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)] transition hover:-translate-y-0.5"
        >
          <div className="flex items-center justify-between text-xs text-stone-500">
            <span>累计采购支出</span>
            <span className="flex h-7 w-7 items-center justify-center rounded-lg bg-rose-50 text-rose-600">
              <ArrowDownRight className="h-4 w-4" />
            </span>
          </div>
          <div className="mt-3 font-mono text-2xl font-bold tabular-nums text-rose-700">
            -¥{formatCents(animCost)}
          </div>
        </div>

        <div
          style={{ animationDelay: "120ms" }}
          className="animate-fade-up rounded-2xl border border-[#E6DEC9] bg-white/95 p-5 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)] transition hover:-translate-y-0.5"
        >
          <div className="flex items-center justify-between text-xs text-stone-500">
            <span>经营净盈利</span>
            <span className="flex h-7 w-7 items-center justify-center rounded-lg bg-amber-50 text-[#A67428]">
              <TrendingUp className="h-4 w-4" />
            </span>
          </div>
          <div
            className={`mt-3 font-mono text-2xl font-bold tabular-nums ${
              animProfit >= 0 ? "text-[#132220]" : "text-rose-700"
            }`}
          >
            ¥{formatCents(animProfit)}
          </div>
        </div>

        <div
          style={{ animationDelay: "180ms" }}
          className="animate-fade-up rounded-2xl border border-[#E6DEC9] bg-white/95 p-5 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)] transition hover:-translate-y-0.5"
        >
          <div className="flex items-center justify-between text-xs text-stone-500">
            <span>交易总笔数</span>
            <span className="flex h-7 w-7 items-center justify-center rounded-lg bg-stone-100 text-stone-600">
              <Receipt className="h-4 w-4" />
            </span>
          </div>
          <div className="mt-3 font-mono text-2xl font-bold tabular-nums text-[#132220]">
            {animCount}
            <span className="ml-1 text-xs font-normal text-stone-400">笔</span>
          </div>
        </div>
      </div>

      {/* Analytics Row: Ring Chart + Recent Window Query */}
      <div className="grid gap-5 lg:grid-cols-2">
        {/* Visual Composition Ring & Bars */}
        <section className="rounded-2xl border border-[#E6DEC9] bg-white/95 p-6 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
          <h2 className="font-serif-display mb-5 text-base font-semibold text-[#132220]">
            收支结构一览
          </h2>

          <div className="flex flex-col items-center gap-6 sm:flex-row">
            {/* Animated SVG Ring */}
            <div className="relative flex h-32 w-32 shrink-0 items-center justify-center">
              <svg className="h-32 w-32 -rotate-90" viewBox="0 0 120 120">
                <circle
                  cx="60"
                  cy="60"
                  r={ringRadius}
                  fill="none"
                  stroke="#F1ECE0"
                  strokeWidth="12"
                />
                {totalFlow > 0 && (
                  <>
                    <circle
                      cx="60"
                      cy="60"
                      r={ringRadius}
                      fill="none"
                      stroke="#E11D48"
                      strokeOpacity="0.72"
                      strokeWidth="12"
                      strokeDasharray={`${ringCircumference} ${ringCircumference}`}
                    />
                    <circle
                      cx="60"
                      cy="60"
                      r={ringRadius}
                      fill="none"
                      stroke="#059669"
                      strokeWidth="12"
                      strokeLinecap="round"
                      strokeDasharray={`${incomeStroke} ${ringCircumference}`}
                      className="transition-all duration-1000 ease-out"
                    />
                  </>
                )}
              </svg>
              <div className="absolute text-center">
                <div className="font-mono text-lg font-bold tabular-nums text-[#132220]">
                  {totalFlow > 0 ? `${incomeShare}%` : "—"}
                </div>
                <div className="text-[10px] text-stone-500">收入占比</div>
              </div>
            </div>

            {/* Progress Bars */}
            <div className="w-full flex-1 space-y-4">
              <div>
                <div className="mb-1.5 flex justify-between text-xs">
                  <span className="font-medium text-emerald-800">售书收入（{incomeShare}%）</span>
                  <span className="font-mono font-semibold tabular-nums text-emerald-700">
                    ¥{report?.totalIncome ?? "0.00"}
                  </span>
                </div>
                <div className="h-3 w-full overflow-hidden rounded-full bg-[#F3EDE0]">
                  <div
                    className="h-full rounded-full bg-gradient-to-r from-emerald-500 to-emerald-600 transition-all duration-1000 ease-out"
                    style={{ width: `${incomeBarPct}%` }}
                  />
                </div>
              </div>

              <div>
                <div className="mb-1.5 flex justify-between text-xs">
                  <span className="font-medium text-rose-800">采购支出（{costShare}%）</span>
                  <span className="font-mono font-semibold tabular-nums text-rose-700">
                    ¥{report?.totalCost ?? "0.00"}
                  </span>
                </div>
                <div className="h-3 w-full overflow-hidden rounded-full bg-[#F3EDE0]">
                  <div
                    className="h-full rounded-full bg-gradient-to-r from-rose-500 to-rose-600 transition-all duration-1000 ease-out"
                    style={{ width: `${costBarPct}%` }}
                  />
                </div>
              </div>
            </div>
          </div>
        </section>

        {/* Recent Transactions Summary */}
        <section className="rounded-2xl border border-[#E6DEC9] bg-white/95 p-6 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
          <div className="mb-4 flex items-center justify-between">
            <div className="flex items-center gap-2">
              <Calculator className="h-4 w-4 text-[#A67428]" />
              <h2 className="font-serif-display text-base font-semibold text-[#132220]">
                近期交易汇总
              </h2>
            </div>
            <div className="flex items-center gap-1">
              {[
                { label: "全部", val: "" },
                { label: "近 5 笔", val: "5" },
                { label: "近 10 笔", val: "10" },
              ].map((preset) => (
                <button
                  key={preset.label}
                  type="button"
                  onClick={() => {
                    setCountInput(preset.val);
                    void querySummary(preset.val);
                  }}
                  className="rounded-full bg-[#F4EFE3] px-2.5 py-1 text-[11px] font-medium text-stone-600 transition hover:bg-[#132220] hover:text-[#F5DFB0]"
                >
                  {preset.label}
                </button>
              ))}
            </div>
          </div>

          <form onSubmit={handleSummarySubmit} className="flex gap-2">
            <input
              type="text"
              value={countInput}
              onChange={(e) => setCountInput(e.target.value)}
              placeholder="输入统计笔数，留空查看全部"
              className="flex-1 rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
            />
            <button
              type="submit"
              className="rounded-xl bg-[#132220] px-4 py-2 text-sm font-medium text-[#F5DFB0] transition hover:bg-[#1E3531] active:scale-95"
            >
              统计
            </button>
          </form>

          {summary && (
            <div className="mt-4 rounded-xl border border-[#EDE5D4] bg-[#FAF6EC] p-4">
              <div className="text-xs text-stone-500">
                统计范围：{summary.count === null ? "全部历史交易" : `最近 ${summary.count} 笔交易`}
              </div>
              {summary.isEmpty ? (
                <div className="mt-2 text-xs text-stone-500">统计笔数为 0，暂无汇总金额</div>
              ) : (
                <div className="mt-2 flex items-center gap-5 font-mono text-lg font-bold tabular-nums">
                  <span className="text-emerald-700">+¥{summary.income}</span>
                  <span className="h-4 w-px bg-[#DFD5C2]" />
                  <span className="text-rose-700">-¥{summary.cost}</span>
                </div>
              )}
            </div>
          )}
        </section>
      </div>

      {/* Transaction Ledger */}
      <section className="overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
        <div className="border-b border-[#EAE1CF] bg-[#FAF6EC]/70 px-6 py-4">
          <h2 className="font-serif-display text-base font-semibold text-[#132220]">
            交易明细流水
          </h2>
        </div>
        <div className="overflow-x-auto">
          <table className="w-full text-left text-sm">
            <thead className="border-b border-[#EAE1CF] bg-[#F5F0E3] text-xs font-semibold text-stone-600">
              <tr>
                <th className="px-6 py-3">单号</th>
                <th className="px-4 py-3">类别</th>
                <th className="px-4 py-3">经办人</th>
                <th className="px-4 py-3">图书 ISBN</th>
                <th className="px-4 py-3 text-right">册数</th>
                <th className="px-6 py-3 text-right">金额</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-[#F1ECE0]">
              {!report || report.records.length === 0 ? (
                <tr>
                  <td colSpan={6} className="px-6 py-12 text-center text-sm text-stone-400">
                    暂无交易记录
                  </td>
                </tr>
              ) : (
                report.records.map((rec) => (
                  <tr key={rec.id} className="transition hover:bg-[#FAF6EC]/80">
                    <td className="px-6 py-3 font-mono text-xs text-stone-400">#{rec.id}</td>
                    <td className="px-4 py-3">
                      <span
                        className={`rounded-full px-2.5 py-0.5 text-xs font-medium ${
                          rec.isIncome
                            ? "bg-emerald-50 text-emerald-800"
                            : "bg-rose-50 text-rose-800"
                        }`}
                      >
                        {rec.isIncome ? "售书收入" : "采购支出"}
                      </span>
                    </td>
                    <td className="px-4 py-3 text-xs font-medium text-stone-800">
                      {rec.operatorId}
                    </td>
                    <td className="px-4 py-3 font-mono text-xs text-stone-600">{rec.isbn}</td>
                    <td className="px-4 py-3 text-right font-mono tabular-nums text-stone-700">
                      {rec.quantity}
                    </td>
                    <td
                      className={`px-6 py-3 text-right font-mono font-semibold tabular-nums ${
                        rec.isIncome ? "text-emerald-700" : "text-rose-700"
                      }`}
                    >
                      {rec.isIncome ? "+" : "-"}¥{rec.amount}
                    </td>
                  </tr>
                ))
              )}
            </tbody>
          </table>
        </div>
      </section>
    </div>
  );
}
