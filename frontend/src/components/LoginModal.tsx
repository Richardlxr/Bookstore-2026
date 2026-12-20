import { ArrowLeftRight, X } from "lucide-react";
import { FormEvent, useState } from "react";
import type { Privilege } from "../api/client";
import { validatePassword, validateUserId } from "../utils/validation";

interface LoginModalProps {
  open: boolean;
  currentPrivilege: Privilege;
  onClose: () => void;
  onSubmit: (userId: string, password?: string) => Promise<void>;
}

export function LoginModal({ open, currentPrivilege, onClose, onSubmit }: LoginModalProps) {
  const [userId, setUserId] = useState("");
  const [password, setPassword] = useState("");
  const [fieldError, setFieldError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);

  if (!open) return null;

  const handleSubmit = async (e: FormEvent) => {
    e.preventDefault();
    const uidErr = validateUserId(userId, "目标账号");
    if (uidErr) {
      setFieldError(uidErr);
      return;
    }
    if (currentPrivilege <= 1 || password.length > 0) {
      const pwErr = validatePassword(password, "密码");
      if (pwErr) {
        setFieldError(pwErr);
        return;
      }
    }

    setFieldError(null);
    setSubmitting(true);
    try {
      await onSubmit(userId, password.length > 0 ? password : undefined);
      setUserId("");
      setPassword("");
      onClose();
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div
      className="animate-modal-backdrop fixed inset-0 z-40 flex items-center justify-center bg-[#0E1917]/48 p-4"
      onClick={(e) => {
        if (e.target === e.currentTarget) {
          setFieldError(null);
          onClose();
        }
      }}
    >
      <div className="animate-modal-card w-full max-w-md overflow-hidden rounded-2xl border border-[#E5DCC9] bg-[#FDFBF6] shadow-2xl">
        <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-white/80 px-6 py-4">
          <div className="flex items-center gap-2.5">
            <div className="flex h-8 w-8 items-center justify-center rounded-xl bg-amber-50 text-[#A67428]">
              <ArrowLeftRight className="h-4 w-4" />
            </div>
            <h3 className="font-serif-display text-base font-semibold text-[#132220]">
              切换账号
            </h3>
          </div>
          <button
            type="button"
            onClick={() => {
              setFieldError(null);
              onClose();
            }}
            className="rounded-lg p-1.5 text-stone-400 transition hover:bg-stone-100 hover:text-stone-700"
          >
            <X className="h-4 w-4" />
          </button>
        </div>

        <form onSubmit={handleSubmit} noValidate className="space-y-4 p-6">
          <div>
            <label className="mb-1.5 block text-xs font-medium text-stone-700">目标账号</label>
            <input
              type="text"
              required
              autoFocus
              value={userId}
              onChange={(e) => {
                setUserId(e.target.value);
                setFieldError(null);
              }}
              placeholder="请输入要切换的账号"
              className="w-full rounded-xl border border-[#DBD0BC] bg-white px-3.5 py-2.5 text-sm transition focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
            />
          </div>

          <div>
            <label className="mb-1.5 block text-xs font-medium text-stone-700">
              密码{currentPrivilege > 1 ? "（切换低权限账号可留空）" : ""}
            </label>
            <input
              type="password"
              required={currentPrivilege <= 1}
              value={password}
              onChange={(e) => {
                setPassword(e.target.value);
                setFieldError(null);
              }}
              placeholder={currentPrivilege > 1 ? "留空可直接切换" : "请输入密码"}
              className="w-full rounded-xl border border-[#DBD0BC] bg-white px-3.5 py-2.5 text-sm transition focus:border-[#C99746] focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
            />
          </div>

          {fieldError && <p className="text-xs text-rose-600">{fieldError}</p>}

          <div className="flex justify-end gap-2 pt-2">
            <button
              type="button"
              onClick={() => {
                setFieldError(null);
                onClose();
              }}
              className="rounded-xl border border-[#DBD0BC] bg-white px-4 py-2 text-sm text-stone-700 transition hover:bg-stone-50 active:scale-[0.98]"
            >
              取消
            </button>
            <button
              type="submit"
              disabled={submitting}
              className="rounded-xl bg-[#132220] px-5 py-2 text-sm font-medium text-[#F5DFB0] shadow-sm transition hover:bg-[#1E3531] active:scale-[0.98] disabled:opacity-50"
            >
              {submitting ? "切换中..." : "确认切换"}
            </button>
          </div>
        </form>
      </div>
    </div>
  );
}
