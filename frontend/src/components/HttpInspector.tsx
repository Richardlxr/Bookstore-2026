import { Activity, ChevronDown, ChevronRight, Trash2, X } from "lucide-react";
import { useEffect, useState } from "react";
import {
  clearApiTraces,
  getApiTraces,
  subscribeApiTraces,
  type ApiTraceEntry,
} from "../api/client";

interface HttpInspectorProps {
  open: boolean;
  floating?: boolean;
  apiBaseUrl: string;
  onClose: () => void;
}

function methodColor(method: string): string {
  switch (method) {
    case "GET":
      return "bg-sky-500/20 text-sky-300 border-sky-500/40";
    case "POST":
      return "bg-emerald-500/20 text-emerald-300 border-emerald-500/40";
    case "PATCH":
    case "PUT":
      return "bg-amber-500/20 text-amber-300 border-amber-500/40";
    case "DELETE":
      return "bg-rose-500/20 text-rose-300 border-rose-500/40";
    default:
      return "bg-stone-500/20 text-stone-300 border-stone-500/40";
  }
}

function statusColor(status: number): string {
  if (status >= 200 && status < 300) return "text-emerald-300";
  if (status >= 400 && status < 500) return "text-amber-300";
  return "text-rose-300";
}

export function HttpInspector({ open, floating = false, apiBaseUrl, onClose }: HttpInspectorProps) {
  const [traces, setTraces] = useState<ApiTraceEntry[]>(() => getApiTraces());
  const [expandedId, setExpandedId] = useState<number | null>(null);

  useEffect(() => subscribeApiTraces(setTraces), []);

  if (!open) return null;

  return (
    <aside
      className={`animate-drawer-in flex h-full w-96 shrink-0 flex-col border-l border-[#263834] bg-[#101C1A] text-stone-200 ${
        floating ? "fixed inset-y-0 right-0 z-50 shadow-2xl" : ""
      }`}
    >
      <div className="flex items-center justify-between border-b border-[#243632] px-4 py-3.5">
        <div className="flex items-center gap-2.5">
          <div className="flex h-7 w-7 items-center justify-center rounded-lg bg-amber-400/15 text-amber-300">
            <Activity className="h-4 w-4" />
          </div>
          <div>
            <h2 className="text-xs font-semibold tracking-wide text-[#F3D89A]">HTTP 交互监视器</h2>
            <p className="font-mono text-[10px] text-stone-400">{apiBaseUrl}</p>
          </div>
        </div>
        <div className="flex items-center gap-1">
          <button
            type="button"
            onClick={clearApiTraces}
            className="rounded-lg p-1.5 text-stone-400 transition hover:bg-white/10 hover:text-stone-100"
            title="清空记录"
          >
            <Trash2 className="h-3.5 w-3.5" />
          </button>
          <button
            type="button"
            onClick={onClose}
            className="rounded-lg p-1.5 text-stone-400 transition hover:bg-white/10 hover:text-stone-100"
            title="收起监视器"
          >
            <X className="h-4 w-4" />
          </button>
        </div>
      </div>

      <div className="flex-1 divide-y divide-[#1D2D2A] overflow-y-auto">
        {traces.length === 0 ? (
          <div className="p-8 text-center text-xs leading-relaxed text-stone-400">
            在页面中进行任意操作，这里会实时捕获前后端交互的 HTTP 报文与 JSON 数据。
          </div>
        ) : (
          traces.map((entry) => {
            const expanded = expandedId === entry.id;
            return (
              <div key={entry.id} className="text-xs">
                <button
                  type="button"
                  onClick={() => setExpandedId(expanded ? null : entry.id)}
                  className="no-spring flex w-full items-center gap-2 px-3.5 py-2.5 text-left hover:bg-white/5"
                >
                  {expanded ? (
                    <ChevronDown className="h-3.5 w-3.5 shrink-0 text-stone-400" />
                  ) : (
                    <ChevronRight className="h-3.5 w-3.5 shrink-0 text-stone-400" />
                  )}
                  <span
                    className={`rounded border px-1.5 py-0.5 font-mono text-[10px] font-semibold ${methodColor(entry.method)}`}
                  >
                    {entry.method}
                  </span>
                  <span className="flex-1 truncate font-mono text-stone-200" title={entry.path}>
                    {entry.path}
                  </span>
                  <span
                    className={`font-mono font-semibold tabular-nums ${statusColor(entry.status)}`}
                  >
                    {entry.status}
                  </span>
                  <span className="font-mono text-[10px] text-stone-500 tabular-nums">
                    {entry.durationMs}ms
                  </span>
                </button>

                {expanded && (
                  <div className="space-y-2.5 bg-[#0A1312] px-3.5 pb-3.5 pt-1.5">
                    <div className="flex items-center justify-between text-[10px] text-stone-400">
                      <span>时间：{entry.timestamp}</span>
                      <span>HTTP {entry.status}</span>
                    </div>
                    {entry.requestBody && (
                      <div>
                        <div className="mb-1 text-[10px] font-semibold tracking-wider text-stone-400 uppercase">
                          Request Body
                        </div>
                        <pre className="max-h-40 overflow-auto rounded-lg border border-white/5 bg-black/40 p-2.5 font-mono text-[11px] text-emerald-200">
                          {entry.requestBody}
                        </pre>
                      </div>
                    )}
                    <div>
                      <div className="mb-1 text-[10px] font-semibold tracking-wider text-stone-400 uppercase">
                        Response Body
                      </div>
                      <pre className="max-h-56 overflow-auto rounded-lg border border-white/5 bg-black/40 p-2.5 font-mono text-[11px] text-sky-200">
                        {entry.responseBody ?? "(204 No Content)"}
                      </pre>
                    </div>
                  </div>
                )}
              </div>
            );
          })
        )}
      </div>
    </aside>
  );
}
