import { ClipboardList, RefreshCw, Users } from "lucide-react";
import { useCallback, useEffect, useState } from "react";
import {
  behaviorBadgeClass,
  behaviorLabel,
  extractErrorMessage,
  privilegeBadgeClass,
  privilegeLabel,
  type BehaviorType,
  type BookstoreApiClient,
  type EmployeeReport,
  type SystemLog,
} from "../api/client";

interface AuditPageProps {
  api: BookstoreApiClient;
  onNotify: (kind: "success" | "error" | "info", message: string) => void;
}

const BEHAVIOR_TYPES: BehaviorType[] = [
  "BUY",
  "IMPORT",
  "MODIFY",
  "SELECT",
  "USERADD",
  "REGISTER",
  "PASSWD",
  "DELETE",
  "SU",
  "LOGOUT",
];

export function AuditPage({ api, onNotify }: AuditPageProps) {
  const [tab, setTab] = useState<"employees" | "system">("employees");
  const [empReport, setEmpReport] = useState<EmployeeReport | null>(null);
  const [systemLog, setSystemLog] = useState<SystemLog | null>(null);
  const [behaviorFilter, setBehaviorFilter] = useState<string>("ALL");
  const [loading, setLoading] = useState(false);

  const loadAuditData = useCallback(async () => {
    setLoading(true);
    try {
      const [empRes, sysRes] = await Promise.all([
        api.GET("/api/v1/reports/employees"),
        api.GET("/api/v1/logs/system"),
      ]);
      if (empRes.error || !empRes.data) {
        onNotify("error", extractErrorMessage(empRes.error, "加载店员工作记录失败"));
      } else {
        setEmpReport(empRes.data);
      }

      if (sysRes.error || !sysRes.data) {
        onNotify("error", extractErrorMessage(sysRes.error, "加载门店全部动态失败"));
      } else {
        setSystemLog(sysRes.data);
      }
    } finally {
      setLoading(false);
    }
  }, [api, onNotify]);

  useEffect(() => {
    void loadAuditData();
  }, [loadAuditData]);

  const filteredOperations =
    systemLog?.operationLogs.filter(
      (entry) => behaviorFilter === "ALL" || entry.behaviorType === behaviorFilter,
    ) ?? [];

  return (
    <div className="space-y-6">
      {/* Header */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <h1 className="font-serif-display text-2xl font-semibold text-[#132220]">
          门店运营动态
        </h1>

        <button
          type="button"
          onClick={() => void loadAuditData()}
          className="inline-flex items-center gap-1.5 rounded-xl border border-[#DDD3BE] bg-white px-3.5 py-2 text-xs font-medium text-stone-700 shadow-2xs transition hover:bg-[#FAF6EC] active:scale-95"
        >
          <RefreshCw className={`h-3.5 w-3.5 ${loading ? "animate-spin" : ""}`} />
          刷新
        </button>
      </div>

      {/* Segmented Tabs with spring slider */}
      <div className="relative inline-grid grid-cols-2 rounded-2xl border border-[#E6DEC9] bg-white p-1.5 shadow-2xs">
        <div
          aria-hidden="true"
          className="spring-slider pointer-events-none absolute inset-y-1.5 left-1.5 w-[calc(50%-6px)] rounded-xl bg-[#132220] shadow-xs"
          style={{
            transform: `translate3d(${tab === "system" ? "100%" : "0%"}, 0, 0)`,
          }}
        />
        <button
          type="button"
          onClick={() => setTab("employees")}
          className={`relative z-10 inline-flex items-center justify-center gap-1.5 rounded-xl px-4 py-2 text-sm font-medium ${
            tab === "employees" ? "text-[#F5DFB0]" : "text-stone-600 hover:text-[#132220]"
          }`}
        >
          <Users className="h-4 w-4" />
          店员工作记录
        </button>
        <button
          type="button"
          onClick={() => setTab("system")}
          className={`relative z-10 inline-flex items-center justify-center gap-1.5 rounded-xl px-4 py-2 text-sm font-medium ${
            tab === "system" ? "text-[#F5DFB0]" : "text-stone-600 hover:text-[#132220]"
          }`}
        >
          <ClipboardList className="h-4 w-4" />
          门店全部动态
        </button>
      </div>

      {tab === "employees" ? (
        <div key="employees" className="animate-fade-up space-y-4">
          <div className="flex flex-wrap items-center gap-6 rounded-2xl border border-[#E6DEC9] bg-white/95 px-6 py-4 text-sm shadow-2xs">
            <div>
              <span className="text-xs text-stone-500">活跃店员</span>
              <div className="mt-0.5 font-mono text-xl font-bold text-[#132220]">
                {empReport?.employees.length ?? 0}
                <span className="ml-1 text-xs font-normal text-stone-400">位</span>
              </div>
            </div>
            <span className="h-8 w-px bg-[#EAE1CF]" />
            <div>
              <span className="text-xs text-stone-500">累计服务操作</span>
              <div className="mt-0.5 font-mono text-xl font-bold text-[#132220]">
                {empReport?.totalOperationCount ?? 0}
                <span className="ml-1 text-xs font-normal text-stone-400">次</span>
              </div>
            </div>
          </div>

          {!empReport || empReport.employees.length === 0 ? (
            <div className="rounded-2xl border border-dashed border-[#DDD2BC] bg-white/70 py-14 text-center text-sm text-stone-400">
              暂无店员工作记录
            </div>
          ) : (
            empReport.employees.map((emp, idx) => (
              <section
                key={emp.operatorId}
                style={{ animationDelay: `${Math.min(idx * 50, 250)}ms` }}
                className="animate-fade-up overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]"
              >
                <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-[#FAF6EC]/80 px-6 py-3.5">
                  <div className="flex items-center gap-3">
                    <div className="flex h-8 w-8 items-center justify-center rounded-full bg-[#132220] font-serif-display text-xs font-bold text-[#F5DFB0]">
                      {emp.operatorId.slice(0, 1).toUpperCase()}
                    </div>
                    <span className="font-semibold text-[#132220]">{emp.operatorId}</span>
                    <span className="rounded-full border border-emerald-200 bg-emerald-50 px-2.5 py-0.5 text-xs font-medium text-emerald-800">
                      店员
                    </span>
                  </div>
                  <span className="font-mono text-xs text-stone-500">
                    共 {emp.operationCount} 条记录
                  </span>
                </div>
                <table className="w-full text-left text-sm">
                  <thead className="border-b border-[#F1ECE0] text-xs text-stone-500">
                    <tr>
                      <th className="px-6 py-2.5">编号</th>
                      <th className="px-4 py-2.5">动态类型</th>
                      <th className="px-4 py-2.5">涉及成员</th>
                      <th className="px-6 py-2.5">涉及图书</th>
                    </tr>
                  </thead>
                  <tbody className="divide-y divide-[#F1ECE0]">
                    {emp.operations.map((op) => (
                      <tr key={op.logId} className="transition hover:bg-[#FAF6EC]/70">
                        <td className="px-6 py-2.5 font-mono text-xs text-stone-400">
                          #{op.logId}
                        </td>
                        <td className="px-4 py-2.5">
                          <span
                            className={`inline-flex rounded-full border px-2.5 py-0.5 text-xs font-medium ${behaviorBadgeClass(op.behaviorType)}`}
                          >
                            {behaviorLabel(op.behaviorType)}
                          </span>
                        </td>
                        <td className="px-4 py-2.5 text-xs text-stone-700">
                          {op.targetUserId ?? "—"}
                        </td>
                        <td className="px-6 py-2.5 font-mono text-xs text-stone-600">
                          {op.targetIsbn ?? "—"}
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </section>
            ))
          )}
        </div>
      ) : (
        <div key="system" className="animate-fade-up space-y-5">
          {/* Operation Timeline Table */}
          <section className="overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
            <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#EAE1CF] bg-[#FAF6EC]/70 px-6 py-3.5">
              <h2 className="font-serif-display text-base font-semibold text-[#132220]">
                全部操作记录
                <span className="ml-2 font-mono text-xs font-normal text-stone-500">
                  {filteredOperations.length} / {systemLog?.operationLogs.length ?? 0}
                </span>
              </h2>
              <select
                value={behaviorFilter}
                onChange={(e) => setBehaviorFilter(e.target.value)}
                className="rounded-xl border border-[#DDD3BE] bg-white px-3 py-1.5 text-xs text-stone-700 focus:border-[#C99746] focus:outline-none"
              >
                <option value="ALL">全部类型</option>
                {BEHAVIOR_TYPES.map((b) => (
                  <option key={b} value={b}>
                    {behaviorLabel(b)}
                  </option>
                ))}
              </select>
            </div>
            <div className="overflow-x-auto">
              <table className="w-full text-left text-sm">
                <thead className="border-b border-[#EAE1CF] bg-[#F5F0E3] text-xs font-semibold text-stone-600">
                  <tr>
                    <th className="px-6 py-3">编号</th>
                    <th className="px-4 py-3">操作人</th>
                    <th className="px-4 py-3">身份</th>
                    <th className="px-4 py-3">动作</th>
                    <th className="px-4 py-3">涉及成员</th>
                    <th className="px-6 py-3">涉及图书</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-[#F1ECE0]">
                  {filteredOperations.length === 0 ? (
                    <tr>
                      <td colSpan={6} className="px-6 py-10 text-center text-sm text-stone-400">
                        暂无匹配的动态记录
                      </td>
                    </tr>
                  ) : (
                    filteredOperations.map((op) => (
                      <tr key={op.logId} className="transition hover:bg-[#FAF6EC]/70">
                        <td className="px-6 py-2.5 font-mono text-xs text-stone-400">
                          #{op.logId}
                        </td>
                        <td className="px-4 py-2.5 text-xs font-medium text-[#132220]">
                          {op.operatorId || <span className="text-stone-400">访客</span>}
                        </td>
                        <td className="px-4 py-2.5">
                          <span
                            className={`rounded-full border px-2 py-0.5 text-[11px] font-medium ${privilegeBadgeClass(op.operatorPrivilege)}`}
                          >
                            {privilegeLabel(op.operatorPrivilege)}
                          </span>
                        </td>
                        <td className="px-4 py-2.5">
                          <span
                            className={`inline-flex rounded-full border px-2.5 py-0.5 text-xs font-medium ${behaviorBadgeClass(op.behaviorType)}`}
                          >
                            {behaviorLabel(op.behaviorType)}
                          </span>
                        </td>
                        <td className="px-4 py-2.5 text-xs text-stone-700">
                          {op.targetUserId ?? "—"}
                        </td>
                        <td className="px-6 py-2.5 font-mono text-xs text-stone-600">
                          {op.targetIsbn ?? "—"}
                        </td>
                      </tr>
                    ))
                  )}
                </tbody>
              </table>
            </div>
          </section>

          {/* Finance Records */}
          <section className="overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
            <div className="border-b border-[#EAE1CF] bg-[#FAF6EC]/70 px-6 py-3.5">
              <h2 className="font-serif-display text-base font-semibold text-[#132220]">
                资金往来归档
                <span className="ml-2 font-mono text-xs font-normal text-stone-500">
                  {systemLog?.financeLogs.length ?? 0}
                </span>
              </h2>
            </div>
            <div className="overflow-x-auto">
              <table className="w-full text-left text-sm">
                <thead className="border-b border-[#EAE1CF] bg-[#F5F0E3] text-xs font-semibold text-stone-600">
                  <tr>
                    <th className="px-6 py-3">单号</th>
                    <th className="px-4 py-3">类型</th>
                    <th className="px-4 py-3">经办人</th>
                    <th className="px-4 py-3">ISBN</th>
                    <th className="px-4 py-3 text-right">册数</th>
                    <th className="px-6 py-3 text-right">金额</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-[#F1ECE0]">
                  {!systemLog || systemLog.financeLogs.length === 0 ? (
                    <tr>
                      <td colSpan={6} className="px-6 py-10 text-center text-sm text-stone-400">
                        暂无资金往来记录
                      </td>
                    </tr>
                  ) : (
                    systemLog.financeLogs.map((rec) => (
                      <tr key={rec.id} className="transition hover:bg-[#FAF6EC]/70">
                        <td className="px-6 py-2.5 font-mono text-xs text-stone-400">#{rec.id}</td>
                        <td className="px-4 py-2.5">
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
                        <td className="px-4 py-2.5 text-xs font-medium text-[#132220]">
                          {rec.operatorId}
                        </td>
                        <td className="px-4 py-2.5 font-mono text-xs text-stone-600">{rec.isbn}</td>
                        <td className="px-4 py-2.5 text-right font-mono tabular-nums text-stone-700">
                          {rec.quantity}
                        </td>
                        <td
                          className={`px-6 py-2.5 text-right font-mono font-semibold tabular-nums ${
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
      )}
    </div>
  );
}
