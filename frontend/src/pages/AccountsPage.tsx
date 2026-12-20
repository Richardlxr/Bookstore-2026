import { KeyRound, RefreshCw, ShieldCheck, Trash2, UserPlus, Users } from "lucide-react";
import { FormEvent, useCallback, useEffect, useState } from "react";
import {
  extractErrorMessage,
  privilegeBadgeClass,
  privilegeLabel,
  type AccountSummary,
  type BookstoreApiClient,
  type CreatablePrivilege,
  type SessionState,
} from "../api/client";
import {
  validatePassword,
  validateUserId,
  validateUsername,
} from "../utils/validation";

interface AccountsPageProps {
  api: BookstoreApiClient;
  session: SessionState;
  onNotify: (kind: "success" | "error" | "info", message: string) => void;
}

export function AccountsPage({ api, session, onNotify }: AccountsPageProps) {
  const isStaff = session.currentPrivilege >= 3;
  const isAdmin = session.currentPrivilege >= 7;

  const [accounts, setAccounts] = useState<AccountSummary[]>([]);
  const [loadingList, setLoadingList] = useState(false);

  const [pwUserId, setPwUserId] = useState(session.currentUserId ?? "");
  const [currPassword, setCurrPassword] = useState("");
  const [newPassword, setNewPassword] = useState("");

  const [createUserId, setCreateUserId] = useState("");
  const [createUsername, setCreateUsername] = useState("");
  const [createPassword, setCreatePassword] = useState("");
  const [createPrivilege, setCreatePrivilege] = useState<CreatablePrivilege>(1);

  const [busy, setBusy] = useState(false);

  useEffect(() => {
    setPwUserId(session.currentUserId ?? "");
    if (!isAdmin) {
      setCreatePrivilege(1);
    }
  }, [session.currentUserId, isAdmin]);

  const fetchAccounts = useCallback(async () => {
    if (!isAdmin) {
      setAccounts([]);
      return;
    }
    setLoadingList(true);
    try {
      const { data, error } = await api.GET("/api/v1/accounts");
      if (error || !data) {
        onNotify("error", extractErrorMessage(error, "加载成员列表失败"));
        return;
      }
      setAccounts(data.accounts);
    } finally {
      setLoadingList(false);
    }
  }, [api, isAdmin, onNotify]);

  useEffect(() => {
    void fetchAccounts();
  }, [fetchAccounts, session.depth]);

  const handleChangePassword = async (e: FormEvent) => {
    e.preventDefault();
    const uidErr = validateUserId(pwUserId, "目标账号");
    if (uidErr) {
      onNotify("error", uidErr);
      return;
    }
    if (!isAdmin || currPassword.length > 0) {
      const currErr = validatePassword(currPassword, "当前密码");
      if (currErr) {
        onNotify("error", currErr);
        return;
      }
    }
    const newErr = validatePassword(newPassword, "新密码");
    if (newErr) {
      onNotify("error", newErr);
      return;
    }

    setBusy(true);
    try {
      const { error } = await api.PUT("/api/v1/accounts/{userId}/password", {
        params: { path: { userId: pwUserId } },
        body: {
          newPassword,
          ...(currPassword.length > 0 ? { currentPassword: currPassword } : {}),
        },
      });
      if (error) {
        onNotify("error", extractErrorMessage(error, "修改密码未能完成"));
        return;
      }
      onNotify("success", `账号 ${pwUserId} 的密码已更新`);
      setCurrPassword("");
      setNewPassword("");
    } finally {
      setBusy(false);
    }
  };

  const handleCreateAccount = async (e: FormEvent) => {
    e.preventDefault();
    const uidErr = validateUserId(createUserId, "账号");
    if (uidErr) {
      onNotify("error", uidErr);
      return;
    }
    const nameErr = validateUsername(createUsername, "显示昵称");
    if (nameErr) {
      onNotify("error", nameErr);
      return;
    }
    const pwErr = validatePassword(createPassword, "初始密码");
    if (pwErr) {
      onNotify("error", pwErr);
      return;
    }

    setBusy(true);
    try {
      const { data, error } = await api.POST("/api/v1/accounts", {
        body: {
          userId: createUserId,
          username: createUsername,
          password: createPassword,
          privilege: createPrivilege,
        },
      });
      if (error || !data) {
        onNotify("error", extractErrorMessage(error, "创建成员未能完成"));
        return;
      }
      onNotify("success", `已新增${privilegeLabel(data.privilege)}账号 ${data.userId}`);
      setCreateUserId("");
      setCreateUsername("");
      setCreatePassword("");
      await fetchAccounts();
    } finally {
      setBusy(false);
    }
  };

  const handleDeleteAccount = async (account: AccountSummary) => {
    if (account.isLoggedIn) {
      onNotify("error", "该账号正在使用中，无法移除");
      return;
    }
    if (!window.confirm(`确定要移除账号「${account.userId}」（${account.username}）吗？`)) {
      return;
    }
    const { error } = await api.DELETE("/api/v1/accounts/{userId}", {
      params: { path: { userId: account.userId } },
    });
    if (error) {
      onNotify("error", extractErrorMessage(error, "移除账号未能完成"));
      return;
    }
    onNotify("success", `账号 ${account.userId} 已移除`);
    await fetchAccounts();
  };

  return (
    <div className="space-y-6">
      {/* Header Banner */}
      <div className="flex flex-wrap items-center justify-between gap-3">
        <h1 className="font-serif-display text-2xl font-semibold text-[#132220]">
          成员与账号安全
        </h1>
      </div>

      {/* Action Cards */}
      <div className={`grid gap-5 ${isStaff ? "lg:grid-cols-2" : "max-w-xl"}`}>
        {/* Change Password */}
        <section className="rounded-2xl border border-[#E6DEC9] bg-white/95 p-6 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
          <div className="mb-5 flex items-center gap-3">
            <div className="flex h-10 w-10 items-center justify-center rounded-xl bg-amber-50 text-[#A67428]">
              <KeyRound className="h-5 w-5" />
            </div>
            <h2 className="font-serif-display text-base font-semibold text-[#132220]">
              修改登录密码
            </h2>
          </div>

          <form onSubmit={handleChangePassword} className="space-y-3.5">
            <div>
              <label className="mb-1.5 block text-xs font-medium text-stone-700">目标账号</label>
              <input
                type="text"
                required
                value={pwUserId}
                onChange={(e) => setPwUserId(e.target.value)}
                className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
              />
            </div>

            <div>
              <label className="mb-1.5 block text-xs font-medium text-stone-700">
                当前密码{isAdmin ? "（店长重置可留空）" : ""}
              </label>
              <input
                type="password"
                required={!isAdmin}
                value={currPassword}
                onChange={(e) => setCurrPassword(e.target.value)}
                placeholder={isAdmin ? "留空直接重置该账号密码" : "请输入当前密码"}
                className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
              />
            </div>

            <div>
              <label className="mb-1.5 block text-xs font-medium text-stone-700">新密码</label>
              <input
                type="password"
                required
                value={newPassword}
                onChange={(e) => setNewPassword(e.target.value)}
                placeholder="请输入新密码"
                className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
              />
            </div>

            <button
              type="submit"
              disabled={busy}
              className="mt-1 rounded-xl bg-[#132220] px-5 py-2.5 text-sm font-medium text-[#F5DFB0] shadow-xs transition hover:bg-[#1E3531] active:scale-[0.98] disabled:opacity-50"
            >
              更新密码
            </button>
          </form>
        </section>

        {/* Add Member */}
        {isStaff && (
          <section className="rounded-2xl border border-[#E6DEC9] bg-white/95 p-6 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
            <div className="mb-5 flex items-center gap-3">
              <div className="flex h-10 w-10 items-center justify-center rounded-xl bg-emerald-50 text-emerald-700">
                <UserPlus className="h-5 w-5" />
              </div>
              <h2 className="font-serif-display text-base font-semibold text-[#132220]">
                新增成员账号
              </h2>
            </div>

            <form onSubmit={handleCreateAccount} className="space-y-3.5">
              <div className="grid gap-3 sm:grid-cols-2">
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">账号</label>
                  <input
                    type="text"
                    required
                    value={createUserId}
                    onChange={(e) => setCreateUserId(e.target.value)}
                    placeholder="例如：lin_yuan"
                    className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
                  />
                </div>
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">身份角色</label>
                  <select
                    value={createPrivilege}
                    onChange={(e) => setCreatePrivilege(Number(e.target.value) as CreatablePrivilege)}
                    className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:outline-none"
                  >
                    <option value={1}>会员</option>
                    {isAdmin && <option value={3}>店员</option>}
                  </select>
                </div>
              </div>

              <div className="grid gap-3 sm:grid-cols-2">
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">显示昵称</label>
                  <input
                    type="text"
                    required
                    value={createUsername}
                    onChange={(e) => setCreateUsername(e.target.value)}
                    placeholder="例如：Lin_Yuan"
                    className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
                  />
                </div>
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">初始密码</label>
                  <input
                    type="password"
                    required
                    value={createPassword}
                    onChange={(e) => setCreatePassword(e.target.value)}
                    placeholder="请设置初始密码"
                    className="w-full rounded-xl border border-[#DBD0BC] bg-[#FDFBF6] px-3.5 py-2 text-sm transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
                  />
                </div>
              </div>

              <button
                type="submit"
                disabled={busy}
                className="mt-1 rounded-xl bg-gradient-to-r from-[#1D5B4C] to-[#246E5C] px-5 py-2.5 text-sm font-medium text-white shadow-xs transition hover:brightness-105 active:scale-[0.98] disabled:opacity-50"
              >
                添加成员
              </button>
            </form>
          </section>
        )}
      </div>

      {/* Member Directory (Owner only) */}
      {isAdmin && (
        <section className="overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.14)]">
          <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-[#FAF6EC]/70 px-6 py-4">
            <div className="flex items-center gap-2.5">
              <Users className="h-4 w-4 text-[#A67428]" />
              <h2 className="font-serif-display text-base font-semibold text-[#132220]">
                门店全部成员
              </h2>
              <span className="rounded-full bg-[#EFE8D8] px-2.5 py-0.5 font-mono text-xs text-stone-600">
                {accounts.length}
              </span>
            </div>
            <button
              type="button"
              onClick={() => void fetchAccounts()}
              className="inline-flex items-center gap-1.5 rounded-xl border border-[#DDD3BE] bg-white px-3 py-1.5 text-xs font-medium text-stone-700 transition hover:bg-[#FAF6EC] active:scale-95"
            >
              <RefreshCw className={`h-3.5 w-3.5 ${loadingList ? "animate-spin" : ""}`} />
              刷新
            </button>
          </div>

          <div className="overflow-x-auto">
            <table className="w-full text-left text-sm">
              <thead className="border-b border-[#EAE1CF] bg-[#F5F0E3] text-xs font-semibold text-stone-600">
                <tr>
                  <th className="px-6 py-3">成员</th>
                  <th className="px-4 py-3">角色</th>
                  <th className="px-4 py-3">状态</th>
                  <th className="px-6 py-3 text-right">管理</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-[#F1ECE0]">
                {accounts.map((acc) => {
                  const initial = (acc.username || acc.userId).slice(0, 1).toUpperCase();
                  return (
                    <tr key={acc.userId} className="transition hover:bg-[#FAF6EC]/80">
                      <td className="px-6 py-3.5">
                        <div className="flex items-center gap-3">
                          <div className="flex h-9 w-9 shrink-0 items-center justify-center rounded-full border border-[#E2D6BE] bg-gradient-to-br from-[#F7F1E3] to-[#EAE0CC] font-serif-display text-xs font-bold text-[#132220]">
                            {initial}
                          </div>
                          <div>
                            <div className="font-medium text-[#132220]">{acc.username}</div>
                            <div className="font-mono text-xs text-stone-400">@{acc.userId}</div>
                          </div>
                        </div>
                      </td>
                      <td className="px-4 py-3.5">
                        <span
                          className={`inline-flex items-center gap-1 rounded-full border px-2.5 py-0.5 text-xs font-medium ${privilegeBadgeClass(acc.privilege)}`}
                        >
                          {acc.privilege === 7 && <ShieldCheck className="h-3 w-3" />}
                          {privilegeLabel(acc.privilege)}
                        </span>
                      </td>
                      <td className="px-4 py-3.5">
                        {acc.isLoggedIn ? (
                          <span className="inline-flex items-center gap-1.5 text-xs font-medium text-emerald-700">
                            <span className="h-2 w-2 animate-pulse rounded-full bg-emerald-500" />
                            当前在线
                          </span>
                        ) : (
                          <span className="text-xs text-stone-400">离线</span>
                        )}
                      </td>
                      <td className="px-6 py-3.5 text-right">
                        <div className="inline-flex items-center gap-1.5">
                          <button
                            type="button"
                            onClick={() => {
                              setPwUserId(acc.userId);
                              onNotify("info", `已选定 ${acc.userId}，可在上方直接重置密码`);
                            }}
                            className="rounded-lg border border-[#DDD3BE] bg-white px-2.5 py-1 text-xs font-medium text-stone-700 transition hover:bg-[#FAF6EC] active:scale-95"
                          >
                            重置密码
                          </button>
                          <button
                            type="button"
                            disabled={acc.isLoggedIn}
                            onClick={() => void handleDeleteAccount(acc)}
                            title={acc.isLoggedIn ? "当前在线的账号不可移除" : "移除该账号"}
                            className="inline-flex items-center gap-1 rounded-lg border border-rose-200 bg-rose-50 px-2.5 py-1 text-xs font-medium text-rose-700 transition hover:bg-rose-100 active:scale-95 disabled:cursor-not-allowed disabled:opacity-40"
                          >
                            <Trash2 className="h-3.5 w-3.5" />
                            移除
                          </button>
                        </div>
                      </td>
                    </tr>
                  );
                })}
              </tbody>
            </table>
          </div>
        </section>
      )}
    </div>
  );
}
