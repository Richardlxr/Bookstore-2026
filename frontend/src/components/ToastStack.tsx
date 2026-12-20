import { CheckCircle2, Info, X, XCircle } from "lucide-react";

export interface ToastItem {
  id: number;
  kind: "success" | "error" | "info";
  message: string;
}

interface ToastStackProps {
  toasts: ToastItem[];
  onDismiss: (id: number) => void;
}

export function ToastStack({ toasts, onDismiss }: ToastStackProps) {
  if (toasts.length === 0) return null;

  return (
    <div className="fixed bottom-5 right-5 z-50 flex max-w-sm flex-col gap-2.5">
      {toasts.map((toast) => {
        const tone =
          toast.kind === "success"
            ? {
                card: "border-emerald-200/90 bg-white/95 text-emerald-950",
                bar: "bg-emerald-500",
                icon: <CheckCircle2 className="mt-0.5 h-4 w-4 shrink-0 text-emerald-600" />,
              }
            : toast.kind === "error"
              ? {
                  card: "border-rose-200/90 bg-white/95 text-rose-950",
                  bar: "bg-rose-500",
                  icon: <XCircle className="mt-0.5 h-4 w-4 shrink-0 text-rose-600" />,
                }
              : {
                  card: "border-amber-200/90 bg-white/95 text-amber-950",
                  bar: "bg-amber-500",
                  icon: <Info className="mt-0.5 h-4 w-4 shrink-0 text-amber-600" />,
                };

        return (
          <div
            key={toast.id}
            className={`animate-toast-in relative overflow-hidden rounded-xl border px-4 py-3 text-sm shadow-xl ${tone.card}`}
          >
            <div className="flex items-start gap-2.5">
              {tone.icon}
              <span className="flex-1 text-xs leading-relaxed font-medium">{toast.message}</span>
              <button
                type="button"
                onClick={() => onDismiss(toast.id)}
                className="rounded-md p-0.5 opacity-55 transition hover:opacity-100"
                aria-label="关闭提示"
              >
                <X className="h-3.5 w-3.5" />
              </button>
            </div>
            <div className="absolute inset-x-0 bottom-0 h-0.5 bg-black/5">
              <div className={`animate-toast-progress h-full ${tone.bar}`} />
            </div>
          </div>
        );
      })}
    </div>
  );
}
