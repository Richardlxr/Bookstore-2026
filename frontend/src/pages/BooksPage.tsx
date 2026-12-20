import {
  BookOpen,
  BookPlus,
  LayoutGrid,
  List,
  PackagePlus,
  Pencil,
  RefreshCw,
  Search,
  ShoppingBag,
  Sparkles,
  Tag,
  X,
} from "lucide-react";
import { FormEvent, useCallback, useEffect, useMemo, useState } from "react";
import {
  extractErrorMessage,
  type BookInfo,
  type BookstoreApiClient,
  type SessionState,
} from "../api/client";
import {
  parseStrictPositiveInt32,
  validateAuthor,
  validateBookName,
  validateIsbn,
  validateKeywords,
  validatePrice,
  validateSingleKeyword,
  validateTotalCost,
} from "../utils/validation";

type FilterField = "all" | "isbn" | "name" | "author" | "keyword";
type ViewMode = "shelf" | "table";

interface BooksPageProps {
  api: BookstoreApiClient;
  session: SessionState;
  onSessionChange: (session: SessionState) => void;
  onNotify: (kind: "success" | "error" | "info", message: string) => void;
}

const BOOK_PALETTES = [
  {
    bg: "from-[#1A3530] via-[#142925] to-[#0E1E1B]",
    accent: "text-[#EBD095]",
    border: "border-[#D4A553]/45",
    band: "bg-[#D4A553]/25",
  },
  {
    bg: "from-[#4A2029] via-[#3A1720] to-[#290F16]",
    accent: "text-[#F2D3A4]",
    border: "border-[#E0AE75]/40",
    band: "bg-[#E0AE75]/25",
  },
  {
    bg: "from-[#1F2F49] via-[#172438] to-[#101928]",
    accent: "text-[#D9E2F2]",
    border: "border-[#9CB5D9]/40",
    band: "bg-[#9CB5D9]/25",
  },
  {
    bg: "from-[#5A3D1E] via-[#462E15] to-[#33200D]",
    accent: "text-[#F6DFB0]",
    border: "border-[#E3B86B]/45",
    band: "bg-[#E3B86B]/25",
  },
  {
    bg: "from-[#392746] via-[#2C1D37] to-[#1F1427]",
    accent: "text-[#EBD8F7]",
    border: "border-[#C7A1E0]/40",
    band: "bg-[#C7A1E0]/25",
  },
  {
    bg: "from-[#214247] via-[#193338] to-[#112427]",
    accent: "text-[#D4ECEC]",
    border: "border-[#8AC2C4]/40",
    band: "bg-[#8AC2C4]/25",
  },
];

function paletteForIsbn(isbn: string) {
  let hash = 0;
  for (let i = 0; i < isbn.length; i++) {
    hash = (hash * 31 + isbn.charCodeAt(i)) | 0;
  }
  return BOOK_PALETTES[Math.abs(hash) % BOOK_PALETTES.length];
}

const FILTER_OPTIONS: { id: FilterField; label: string }[] = [
  { id: "all", label: "全部馆藏" },
  { id: "name", label: "书名" },
  { id: "author", label: "作者" },
  { id: "keyword", label: "主题标签" },
  { id: "isbn", label: "ISBN" },
];

export function BooksPage({ api, session, onSessionChange, onNotify }: BooksPageProps) {
  const isStaff = session.currentPrivilege >= 3;

  const [viewMode, setViewMode] = useState<ViewMode>("shelf");
  const [filterField, setFilterField] = useState<FilterField>("all");
  const [filterValue, setFilterValue] = useState("");
  const [books, setBooks] = useState<BookInfo[]>([]);
  const [loading, setLoading] = useState(false);

  // Modal states
  const [buyingBook, setBuyingBook] = useState<BookInfo | null>(null);
  const [buyQuantity, setBuyQuantity] = useState("1");
  const [buyError, setBuyError] = useState<string | null>(null);

  const [editingBook, setEditingBook] = useState<BookInfo | null>(null);
  const [editIsbn, setEditIsbn] = useState("");
  const [editName, setEditName] = useState("");
  const [editAuthor, setEditAuthor] = useState("");
  const [editKeywords, setEditKeywords] = useState("");
  const [editPrice, setEditPrice] = useState("");
  const [editErrors, setEditErrors] = useState<Record<string, string>>({});

  const [importingBook, setImportingBook] = useState<BookInfo | null>(null);
  const [importQuantity, setImportQuantity] = useState("10");
  const [importTotalCost, setImportTotalCost] = useState("");
  const [importErrors, setImportErrors] = useState<Record<string, string>>({});

  const [createOpen, setCreateOpen] = useState(false);
  const [newIsbn, setNewIsbn] = useState("");
  const [newName, setNewName] = useState("");
  const [newAuthor, setNewAuthor] = useState("");
  const [newKeywords, setNewKeywords] = useState("");
  const [newPrice, setNewPrice] = useState("");
  const [createErrors, setCreateErrors] = useState<Record<string, string>>({});

  const [submitting, setSubmitting] = useState(false);

  const inputBorderClass = (hasError: boolean) =>
    hasError
      ? "border-rose-400 bg-rose-50/40 focus:border-rose-500 focus:ring-rose-500/20"
      : "border-[#DBD0BC] bg-white focus:border-[#C99746] focus:ring-[#C99746]/20";

  const fetchBooks = useCallback(
    async (field: FilterField = filterField, value: string = filterValue) => {
      if (field !== "all") {
        const filterErr =
          field === "isbn"
            ? validateIsbn(value)
            : field === "name"
              ? validateBookName(value)
              : field === "author"
                ? validateAuthor(value)
                : validateSingleKeyword(value);
        if (filterErr) {
          onNotify("error", filterErr);
          return;
        }
      }

      setLoading(true);
      try {
        const query =
          field === "all"
            ? undefined
            : field === "isbn"
              ? { isbn: value }
              : field === "name"
                ? { name: value }
                : field === "author"
                  ? { author: value }
                  : { keyword: value };

        const { data, error } = await api.GET("/api/v1/books", {
          params: query ? { query } : {},
        });
        if (error || !data) {
          onNotify("error", extractErrorMessage(error, "加载图书目录失败"));
          return;
        }
        setBooks(data.books);
      } catch (err) {
        onNotify("error", extractErrorMessage(err, "加载图书目录失败"));
      } finally {
        setLoading(false);
      }
    },
    [api, filterField, filterValue, onNotify],
  );

  useEffect(() => {
    void fetchBooks("all", "");
  }, [session.currentUserId, session.depth]); // eslint-disable-line react-hooks/exhaustive-deps

  const totalStock = useMemo(() => books.reduce((sum, b) => sum + b.stock, 0), [books]);

  const handleSearchSubmit = (e: FormEvent) => {
    e.preventDefault();
    void fetchBooks(filterField, filterValue);
  };

  const handleQuickTagSearch = (tag: string) => {
    setFilterField("keyword");
    setFilterValue(tag);
    void fetchBooks("keyword", tag);
  };

  const selectBookOnServer = async (isbn: string): Promise<BookInfo | null> => {
    const { data, error } = await api.POST("/api/v1/session/selected-book", {
      body: { isbn },
    });
    if (error || !data) {
      onNotify("error", extractErrorMessage(error, "定位图书失败"));
      return null;
    }
    onSessionChange(data.session);
    return data.book;
  };

  const openEditModal = async (book: BookInfo) => {
    const selected = await selectBookOnServer(book.isbn);
    if (!selected) return;
    setEditingBook(selected);
    setEditIsbn(selected.isbn);
    setEditName(selected.name);
    setEditAuthor(selected.author);
    setEditKeywords(selected.keywords);
    setEditPrice(selected.price);
    setEditErrors({});
  };

  const openImportModal = async (book: BookInfo) => {
    const selected = await selectBookOnServer(book.isbn);
    if (!selected) return;
    setImportingBook(selected);
    setImportQuantity("10");
    setImportTotalCost("");
    setImportErrors({});
  };

  const handleBuySubmit = async (e: FormEvent) => {
    e.preventDefault();
    if (!buyingBook) return;
    const parsed = parseStrictPositiveInt32(buyQuantity, "购买册数");
    if (parsed.error !== null) {
      setBuyError(parsed.error);
      onNotify("error", parsed.error);
      return;
    }
    if (parsed.value > buyingBook.stock) {
      const msg = `购买册数不能超过当前在架库存（仅剩 ${buyingBook.stock} 册）`;
      setBuyError(msg);
      onNotify("error", msg);
      return;
    }

    setBuyError(null);
    setSubmitting(true);
    try {
      const { data, error } = await api.POST("/api/v1/books/buy", {
        body: { isbn: buyingBook.isbn, quantity: parsed.value },
      });
      if (error || !data) {
        onNotify("error", extractErrorMessage(error, "下单未能完成"));
        return;
      }
      onNotify(
        "success",
        `已购入《${buyingBook.name || buyingBook.isbn}》× ${data.quantity}，实付 ¥${data.totalCost}`,
      );
      setBuyingBook(null);
      await fetchBooks();
    } finally {
      setSubmitting(false);
    }
  };

  const handleEditSubmit = async (e: FormEvent) => {
    e.preventDefault();
    if (!editingBook) return;

    const patchBody: {
      isbn?: string;
      name?: string;
      author?: string;
      keywords?: string;
      price?: string;
    } = {};
    const errors: Record<string, string> = {};

    if (editIsbn !== editingBook.isbn) {
      const err = validateIsbn(editIsbn);
      if (err) errors.isbn = err;
      else patchBody.isbn = editIsbn;
    }
    if (editName !== editingBook.name) {
      const err = validateBookName(editName);
      if (err) errors.name = err;
      else patchBody.name = editName;
    }
    if (editAuthor !== editingBook.author) {
      const err = validateAuthor(editAuthor);
      if (err) errors.author = err;
      else patchBody.author = editAuthor;
    }
    if (editKeywords !== editingBook.keywords) {
      const err = validateKeywords(editKeywords);
      if (err) errors.keywords = err;
      else patchBody.keywords = editKeywords;
    }
    if (editPrice !== editingBook.price) {
      const err = validatePrice(editPrice);
      if (err) errors.price = err;
      else patchBody.price = editPrice;
    }

    if (Object.keys(errors).length > 0) {
      setEditErrors(errors);
      onNotify("error", Object.values(errors)[0]);
      return;
    }

    setEditErrors({});

    if (Object.keys(patchBody).length === 0) {
      onNotify("info", "图书资料未发生变更");
      setEditingBook(null);
      return;
    }

    setSubmitting(true);
    try {
      const { data, error } = await api.PATCH("/api/v1/books/selected", {
        body: patchBody,
      });
      if (error || !data) {
        onNotify("error", extractErrorMessage(error, "保存图书信息失败"));
        return;
      }

      const sessRes = await api.GET("/api/v1/session");
      if (sessRes.data) {
        onSessionChange(sessRes.data);
      }

      onNotify("success", `《${data.name || data.isbn}》资料已更新`);
      setEditingBook(null);
      await fetchBooks();
    } finally {
      setSubmitting(false);
    }
  };

  const handleImportSubmit = async (e: FormEvent) => {
    e.preventDefault();
    if (!importingBook) return;

    const errors: Record<string, string> = {};
    const parsedQty = parseStrictPositiveInt32(importQuantity, "入库册数");
    if (parsedQty.error !== null) {
      errors.quantity = parsedQty.error;
    }
    const costErr = validateTotalCost(importTotalCost);
    if (costErr) {
      errors.totalCost = costErr;
    }

    if (Object.keys(errors).length > 0 || parsedQty.value === null) {
      setImportErrors(errors);
      onNotify("error", Object.values(errors)[0]);
      return;
    }

    setImportErrors({});
    setSubmitting(true);
    try {
      const { data, error } = await api.POST("/api/v1/books/selected/import", {
        body: {
          quantity: parsedQty.value,
          totalCost: importTotalCost,
        },
      });
      if (error || !data) {
        onNotify("error", extractErrorMessage(error, "补货入库未能完成"));
        return;
      }
      onNotify(
        "success",
        `《${data.name || data.isbn}》入库完成，当前在架 ${data.stock} 册`,
      );
      setImportingBook(null);
      await fetchBooks();
    } finally {
      setSubmitting(false);
    }
  };

  const handleCreateSubmit = async (e: FormEvent) => {
    e.preventDefault();

    // Validate ALL fields upfront BEFORE calling selectBookOnServer so an invalid attribute
    // never leaves a half-created empty book on disk.
    const errors: Record<string, string> = {};
    const isbnErr = validateIsbn(newIsbn);
    if (isbnErr) errors.isbn = isbnErr;

    if (newName.length > 0) {
      const nameErr = validateBookName(newName);
      if (nameErr) errors.name = nameErr;
    }
    if (newAuthor.length > 0) {
      const authorErr = validateAuthor(newAuthor);
      if (authorErr) errors.author = authorErr;
    }
    if (newKeywords.length > 0) {
      const kwErr = validateKeywords(newKeywords);
      if (kwErr) errors.keywords = kwErr;
    }
    if (newPrice.length > 0) {
      const priceErr = validatePrice(newPrice);
      if (priceErr) errors.price = priceErr;
    }

    if (Object.keys(errors).length > 0) {
      setCreateErrors(errors);
      onNotify("error", Object.values(errors)[0]);
      return;
    }

    setCreateErrors({});
    setSubmitting(true);
    try {
      const existing = await api.GET("/api/v1/books", {
        params: { query: { isbn: newIsbn } },
      });
      if (existing.data && existing.data.total > 0) {
        const msg = `ISBN ${newIsbn} 已在馆藏中，请直接编辑或补货`;
        setCreateErrors({ isbn: msg });
        onNotify("error", msg);
        return;
      }

      const selected = await selectBookOnServer(newIsbn);
      if (!selected) return;

      const patchBody: {
        name?: string;
        author?: string;
        keywords?: string;
        price?: string;
      } = {};
      if (newName.length > 0) patchBody.name = newName;
      if (newAuthor.length > 0) patchBody.author = newAuthor;
      if (newKeywords.length > 0) patchBody.keywords = newKeywords;
      if (newPrice.length > 0) patchBody.price = newPrice;

      if (Object.keys(patchBody).length > 0) {
        const { error: patchError } = await api.PATCH("/api/v1/books/selected", {
          body: patchBody,
        });
        if (patchError) {
          onNotify("error", extractErrorMessage(patchError, "部分图书信息未能保存"));
          await fetchBooks();
          return;
        }
      }

      onNotify("success", `新书《${newName || newIsbn}》已上架`);
      setCreateOpen(false);
      setNewIsbn("");
      setNewName("");
      setNewAuthor("");
      setNewKeywords("");
      setNewPrice("");
      setCreateErrors({});
      await fetchBooks();
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div className="space-y-6">
      {/* Editorial Hero Banner */}
      <div className="relative overflow-hidden rounded-2xl border border-[#E5DAC5] bg-gradient-to-r from-[#162925] via-[#1C332E] to-[#223E38] p-6 text-[#F7EEDB] shadow-lg">
        <div className="pointer-events-none absolute -right-10 -top-10 h-44 w-44 rounded-full bg-[radial-gradient(circle,rgba(212,165,83,0.22)_0%,transparent_70%)]" />
        <div className="relative z-10 flex flex-wrap items-center justify-between gap-4">
          <div>
            <div className="inline-flex items-center gap-1.5 text-[11px] tracking-[0.2em] text-[#E4C27D] uppercase">
              <Sparkles className="h-3.5 w-3.5" />
              <span>墨韵藏书阁</span>
            </div>
            <h1 className="font-serif-display mt-1 text-2xl font-semibold tracking-wide text-white">
              发现与典藏每一本好书
            </h1>
            <p className="mt-1 text-xs text-stone-300/85">
              当前陈列 <strong className="font-mono text-[#F4D99B]">{books.length}</strong>{" "}
              种精选图书 · 在架总计{" "}
              <strong className="font-mono text-[#F4D99B]">{totalStock}</strong> 册
            </p>
          </div>

          <div className="flex flex-wrap items-center gap-2.5">
            {/* View Mode Toggle with spring slider */}
            <div className="relative grid grid-cols-2 rounded-xl border border-white/15 bg-black/20 p-1">
              <div
                aria-hidden="true"
                className="spring-slider pointer-events-none absolute inset-y-1 left-1 w-[calc(50%-4px)] rounded-lg bg-[#E7C782] shadow-xs"
                style={{
                  transform: `translate3d(${viewMode === "table" ? "100%" : "0%"}, 0, 0)`,
                }}
              />
              <button
                type="button"
                onClick={() => setViewMode("shelf")}
                className={`relative z-10 inline-flex items-center justify-center gap-1.5 rounded-lg px-2.5 py-1.5 text-xs font-medium ${
                  viewMode === "shelf" ? "text-[#132220]" : "text-stone-300 hover:text-white"
                }`}
              >
                <LayoutGrid className="h-3.5 w-3.5" />
                书架视图
              </button>
              <button
                type="button"
                onClick={() => setViewMode("table")}
                className={`relative z-10 inline-flex items-center justify-center gap-1.5 rounded-lg px-2.5 py-1.5 text-xs font-medium ${
                  viewMode === "table" ? "text-[#132220]" : "text-stone-300 hover:text-white"
                }`}
              >
                <List className="h-3.5 w-3.5" />
                列表视图
              </button>
            </div>

            <button
              type="button"
              onClick={() => void fetchBooks()}
              className="inline-flex items-center gap-1.5 rounded-xl border border-white/15 bg-white/12 px-3 py-2 text-xs font-medium text-stone-100 hover:bg-white/22"
            >
              <RefreshCw className={`h-3.5 w-3.5 ${loading ? "animate-spin" : ""}`} />
              刷新
            </button>

            {isStaff && (
              <button
                type="button"
                onClick={() => {
                  setCreateErrors({});
                  setCreateOpen(true);
                }}
                className="inline-flex items-center gap-1.5 rounded-xl bg-gradient-to-r from-[#D4A553] to-[#C28C36] px-4 py-2 text-xs font-semibold text-[#132220] shadow-md transition hover:brightness-105 active:scale-[0.97]"
              >
                <BookPlus className="h-4 w-4" />
                新增图书
              </button>
            )}
          </div>
        </div>
      </div>

      {/* Pill Filter + Search Bar */}
      <form
        onSubmit={handleSearchSubmit}
        className="space-y-3 rounded-2xl border border-[#E6DEC9] bg-white p-4 shadow-xs"
      >
        <div className="flex flex-wrap items-center gap-1.5">
          {FILTER_OPTIONS.map((opt) => {
            const active = filterField === opt.id;
            return (
              <button
                key={opt.id}
                type="button"
                onClick={() => {
                  setFilterField(opt.id);
                  if (opt.id === "all") {
                    setFilterValue("");
                    void fetchBooks("all", "");
                  }
                }}
                className={`rounded-full px-3.5 py-1 text-xs font-medium transition-all duration-200 active:scale-95 ${
                  active
                    ? "bg-[#132220] text-[#F5DFB0] shadow-xs"
                    : "bg-[#F4EFE3] text-stone-600 hover:bg-[#EAE1CE] hover:text-[#132220]"
                }`}
              >
                {opt.label}
              </button>
            );
          })}
        </div>

        {filterField !== "all" && (
          <div className="animate-fade-up flex flex-wrap items-center gap-2">
            <div className="relative min-w-[240px] flex-1">
              <Search className="pointer-events-none absolute left-3.5 top-1/2 h-4 w-4 -translate-y-1/2 text-stone-400" />
              <input
                type="text"
                value={filterValue}
                onChange={(e) => setFilterValue(e.target.value)}
                placeholder={
                  filterField === "isbn"
                    ? "输入完整 ISBN 编号"
                    : filterField === "name"
                      ? "输入完整书名"
                      : filterField === "author"
                        ? "输入作者姓名"
                        : "输入单个主题标签"
                }
                className="w-full rounded-xl border border-[#DDD3BE] bg-[#FDFBF6] py-2.5 pl-10 pr-4 text-sm text-[#132220] transition focus:border-[#C99746] focus:bg-white focus:ring-2 focus:ring-[#C99746]/20 focus:outline-none"
              />
            </div>
            <button
              type="submit"
              className="inline-flex items-center gap-1.5 rounded-xl bg-[#132220] px-5 py-2.5 text-sm font-medium text-[#F5DFB0] shadow-xs transition hover:bg-[#1E3531] active:scale-[0.98]"
            >
              <Search className="h-4 w-4" />
              搜索
            </button>
          </div>
        )}
      </form>

      {/* Empty / Loading State */}
      {books.length === 0 ? (
        <div className="animate-fade-up flex flex-col items-center justify-center rounded-2xl border border-dashed border-[#DDD2BC] bg-white/70 py-16 text-center">
          <div className="flex h-14 w-14 items-center justify-center rounded-2xl bg-[#F3ECE0] text-[#A6782B]">
            <BookOpen className="h-7 w-7" />
          </div>
          <p className="font-serif-display mt-4 text-base font-medium text-[#132220]">
            {loading ? "正在整理书架..." : "书架上暂时空空如也"}
          </p>
          <p className="mt-1 text-xs text-stone-500">
            {filterField !== "all"
              ? "换个关键词试试，或切回「全部馆藏」"
              : isStaff
                ? "点击右上角「新增图书」，上架第一本馆藏作品"
                : "新书正在路上，敬请期待"}
          </p>
        </div>
      ) : viewMode === "shelf" ? (
        /* ==================== 3D Book-Card Gallery View ==================== */
        <div className="grid gap-5 sm:grid-cols-2 lg:grid-cols-3">
          {books.map((book, idx) => {
            const palette = paletteForIsbn(book.isbn);
            return (
              <article
                key={book.isbn}
                style={{ animationDelay: `${Math.min(idx * 65, 450)}ms` }}
                className="animate-fade-up group flex flex-col justify-between rounded-2xl border border-[#E6DEC9] bg-white/95 p-5 shadow-[0_8px_24px_-14px_rgba(19,34,32,0.16)] transition duration-500 hover:-translate-y-1 hover:border-[#D4A553]/70 hover:shadow-[0_18px_36px_-14px_rgba(19,34,32,0.22)]"
              >
                {/* Top: 3D Mini Hardcover + Metadata */}
                <div className="flex gap-4">
                  {/* 3D Miniature Book Cover */}
                  <div
                    className={`book-card-cover relative flex h-36 w-25 shrink-0 flex-col justify-between overflow-hidden rounded-r-lg rounded-l-[3px] border bg-gradient-to-br p-3 shadow-md ${palette.bg} ${palette.border}`}
                  >
                    {/* Left spine groove */}
                    <div className="pointer-events-none absolute inset-y-0 left-0 w-2.5 bg-gradient-to-r from-black/45 via-white/10 to-transparent" />
                    {/* Subtle gold border inset */}
                    <div className="pointer-events-none absolute inset-1.5 rounded-r border border-white/12" />
                    <div className={`relative z-10 h-1 w-8 rounded-full ${palette.band}`} />
                    <div className="relative z-10 my-auto pl-1">
                      <div
                        className={`font-serif-display line-clamp-3 text-xs leading-snug font-semibold ${palette.accent}`}
                      >
                        {book.name || "无题典藏"}
                      </div>
                    </div>
                    <div className="relative z-10 truncate pl-1 text-[9px] text-white/65">
                      {book.author || "佚名"}
                    </div>
                  </div>

                  {/* Book Details */}
                  <div className="flex min-w-0 flex-1 flex-col justify-between">
                    <div>
                      <h3
                        className="font-serif-display line-clamp-2 text-base font-semibold leading-snug text-[#132220]"
                        title={book.name || book.isbn}
                      >
                        {book.name || "未命名图书"}
                      </h3>
                      <p className="mt-1 truncate text-xs text-stone-500">
                        {book.author || "作者待补充"}
                      </p>
                      <p className="mt-1 truncate font-mono text-[11px] text-stone-400">
                        ISBN {book.isbn}
                      </p>
                    </div>

                    {/* Price & Stock */}
                    <div className="mt-3 flex items-baseline justify-between gap-2">
                      <span className="font-mono text-lg font-bold tabular-nums text-[#9B6B24]">
                        ¥{book.price}
                      </span>
                      <span
                        className={`rounded-full px-2 py-0.5 text-[11px] font-medium tabular-nums ${
                          book.stock > 5
                            ? "bg-emerald-50 text-emerald-800"
                            : book.stock > 0
                              ? "bg-amber-50 text-amber-800"
                              : "bg-stone-100 text-stone-500"
                        }`}
                      >
                        {book.stock > 0 ? `在架 ${book.stock} 册` : "暂时缺货"}
                      </span>
                    </div>
                  </div>
                </div>

                {/* Clickable Keyword Tags */}
                {book.keywordList.length > 0 && (
                  <div className="mt-4 flex flex-wrap gap-1.5 border-t border-[#F1EBD9] pt-3">
                    {book.keywordList.map((kw) => (
                      <button
                        key={kw}
                        type="button"
                        onClick={() => handleQuickTagSearch(kw)}
                        className="inline-flex items-center gap-1 rounded-full bg-[#F5F0E3] px-2.5 py-0.5 text-[11px] text-stone-700 transition hover:bg-[#132220] hover:text-[#F5DFB0]"
                      >
                        <Tag className="h-2.5 w-2.5 opacity-65" />
                        {kw}
                      </button>
                    ))}
                  </div>
                )}

                {/* Action Footer */}
                <div className="mt-4 flex items-center gap-2 border-t border-[#F1EBD9] pt-3.5">
                  <button
                    type="button"
                    disabled={book.stock === 0}
                    onClick={() => {
                      setBuyingBook(book);
                      setBuyQuantity("1");
                      setBuyError(null);
                    }}
                    className="inline-flex flex-1 items-center justify-center gap-1.5 rounded-xl bg-[#132220] px-3 py-2 text-xs font-semibold text-[#F5DFB0] shadow-2xs transition hover:bg-[#1E3531] active:scale-[0.97] disabled:cursor-not-allowed disabled:bg-stone-200 disabled:text-stone-400"
                  >
                    <ShoppingBag className="h-3.5 w-3.5" />
                    {book.stock > 0 ? "立即购买" : "已售罄"}
                  </button>

                  {isStaff && (
                    <>
                      <button
                        type="button"
                        onClick={() => void openEditModal(book)}
                        className="inline-flex items-center justify-center gap-1 rounded-xl border border-[#DFD5C2] bg-[#FAF6EC] px-3 py-2 text-xs font-medium text-[#1D302D] transition hover:border-[#C99746] hover:bg-white active:scale-[0.97]"
                        title="编辑图书资料"
                      >
                        <Pencil className="h-3.5 w-3.5" />
                        编辑
                      </button>
                      <button
                        type="button"
                        onClick={() => void openImportModal(book)}
                        className="inline-flex items-center justify-center gap-1 rounded-xl border border-amber-200 bg-amber-50/90 px-3 py-2 text-xs font-medium text-amber-900 transition hover:bg-amber-100 active:scale-[0.97]"
                        title="采购补货"
                      >
                        <PackagePlus className="h-3.5 w-3.5" />
                        入库
                      </button>
                    </>
                  )}
                </div>
              </article>
            );
          })}
        </div>
      ) : (
        /* ==================== Clean Catalog Table View ==================== */
        <div className="animate-fade-up overflow-hidden rounded-2xl border border-[#E6DEC9] bg-white/95 shadow-xs">
          <div className="overflow-x-auto">
            <table className="w-full text-left text-sm">
              <thead className="border-b border-[#E8E0CF] bg-[#F5F0E3] text-xs font-semibold text-stone-600">
                <tr>
                  <th className="px-4 py-3.5">书名</th>
                  <th className="px-4 py-3.5">作者</th>
                  <th className="px-4 py-3.5">ISBN</th>
                  <th className="px-4 py-3.5">标签</th>
                  <th className="px-4 py-3.5 text-right">售价</th>
                  <th className="px-4 py-3.5 text-right">在架</th>
                  <th className="px-4 py-3.5 text-right">操作</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-[#F1ECE0]">
                {books.map((book) => (
                  <tr key={book.isbn} className="transition hover:bg-[#FAF6EC]/80">
                    <td className="px-4 py-3.5 font-serif-display font-semibold text-[#132220]">
                      {book.name || <span className="text-stone-400 italic">未命名图书</span>}
                    </td>
                    <td className="px-4 py-3.5 text-stone-600">{book.author || "—"}</td>
                    <td className="px-4 py-3.5 font-mono text-xs text-stone-500">{book.isbn}</td>
                    <td className="px-4 py-3.5">
                      {book.keywordList.length > 0 ? (
                        <div className="flex flex-wrap gap-1">
                          {book.keywordList.map((kw) => (
                            <button
                              key={kw}
                              type="button"
                              onClick={() => handleQuickTagSearch(kw)}
                              className="rounded-full bg-[#F3EDE0] px-2 py-0.5 text-[11px] text-stone-700 transition hover:bg-[#132220] hover:text-[#F5DFB0]"
                            >
                              {kw}
                            </button>
                          ))}
                        </div>
                      ) : (
                        <span className="text-stone-400">—</span>
                      )}
                    </td>
                    <td className="px-4 py-3.5 text-right font-mono font-semibold tabular-nums text-[#9B6B24]">
                      ¥{book.price}
                    </td>
                    <td className="px-4 py-3.5 text-right font-mono tabular-nums">
                      <span
                        className={`rounded-full px-2.5 py-0.5 text-xs font-medium ${
                          book.stock > 0
                            ? "bg-emerald-50 text-emerald-800"
                            : "bg-stone-100 text-stone-500"
                        }`}
                      >
                        {book.stock}
                      </span>
                    </td>
                    <td className="px-4 py-3.5 text-right">
                      <div className="inline-flex items-center gap-1.5">
                        <button
                          type="button"
                          disabled={book.stock === 0}
                          onClick={() => {
                            setBuyingBook(book);
                            setBuyQuantity("1");
                            setBuyError(null);
                          }}
                          className="inline-flex items-center gap-1 rounded-lg bg-[#132220] px-2.5 py-1 text-xs font-medium text-[#F5DFB0] transition hover:bg-[#1E3531] active:scale-95 disabled:opacity-35"
                        >
                          <ShoppingBag className="h-3.5 w-3.5" />
                          购买
                        </button>
                        {isStaff && (
                          <>
                            <button
                              type="button"
                              onClick={() => void openEditModal(book)}
                              className="inline-flex items-center gap-1 rounded-lg border border-[#DDD3BE] bg-white px-2.5 py-1 text-xs text-stone-700 transition hover:bg-[#FAF6EC] active:scale-95"
                            >
                              <Pencil className="h-3.5 w-3.5" />
                              编辑
                            </button>
                            <button
                              type="button"
                              onClick={() => void openImportModal(book)}
                              className="inline-flex items-center gap-1 rounded-lg border border-amber-200 bg-amber-50 px-2.5 py-1 text-xs font-medium text-amber-900 transition hover:bg-amber-100 active:scale-95"
                            >
                              <PackagePlus className="h-3.5 w-3.5" />
                              入库
                            </button>
                          </>
                        )}
                      </div>
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      )}

      {/* ==================== Buy Modal ==================== */}
      {buyingBook && (
        <div
          className="animate-modal-backdrop fixed inset-0 z-40 flex items-center justify-center bg-[#0E1917]/48 p-4"
          onClick={(e) => {
            if (e.target === e.currentTarget) setBuyingBook(null);
          }}
        >
          <div className="animate-modal-card w-full max-w-md overflow-hidden rounded-2xl border border-[#E5DCC9] bg-[#FDFBF6] shadow-2xl">
            <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-white/80 px-6 py-4">
              <h3 className="font-serif-display text-base font-semibold text-[#132220]">
                购买确认
              </h3>
              <button
                type="button"
                onClick={() => setBuyingBook(null)}
                className="rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
              >
                <X className="h-4 w-4" />
              </button>
            </div>
            <form onSubmit={handleBuySubmit} className="space-y-4 p-6">
              <div className="rounded-xl border border-[#E9E0CE] bg-white p-4">
                <div className="font-serif-display text-base font-semibold text-[#132220]">
                  《{buyingBook.name || "未命名图书"}》
                </div>
                <div className="mt-1 flex items-center justify-between text-xs text-stone-500">
                  <span>{buyingBook.author || "作者待补充"}</span>
                  <span className="font-mono">ISBN {buyingBook.isbn}</span>
                </div>
                <div className="mt-3 flex items-center justify-between border-t border-[#F2ECE0] pt-2.5 text-xs">
                  <span className="text-stone-600">单价 ¥{buyingBook.price}</span>
                  <span className="text-emerald-700">当前在架 {buyingBook.stock} 册</span>
                </div>
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">购买册数</label>
                <input
                  type="text"
                  inputMode="numeric"
                  required
                  value={buyQuantity}
                  onChange={(e) => {
                    setBuyQuantity(e.target.value);
                    setBuyError(null);
                  }}
                  className={`w-full rounded-xl border px-3.5 py-2.5 text-sm tabular-nums focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(buyError))}`}
                />
                {buyError && <p className="mt-1 text-xs text-rose-600">{buyError}</p>}
              </div>

              <div className="flex items-center justify-between rounded-xl border border-emerald-200 bg-emerald-50/80 px-4 py-3 text-sm">
                <span className="font-medium text-emerald-900">订单总计</span>
                <span className="font-mono text-lg font-bold tabular-nums text-emerald-900">
                  ¥
                  {(
                    ((parseStrictPositiveInt32(buyQuantity).value ?? 0) * buyingBook.priceCents) /
                    100
                  ).toFixed(2)}
                </span>
              </div>

              <div className="flex justify-end gap-2 pt-1">
                <button
                  type="button"
                  onClick={() => setBuyingBook(null)}
                  className="rounded-xl border border-[#DBD0BC] bg-white px-4 py-2 text-sm text-stone-700 transition hover:bg-stone-50"
                >
                  取消
                </button>
                <button
                  type="submit"
                  disabled={submitting}
                  className="rounded-xl bg-[#132220] px-5 py-2 text-sm font-medium text-[#F5DFB0] shadow-sm transition hover:bg-[#1E3531] active:scale-[0.98] disabled:opacity-50"
                >
                  {submitting ? "正在结算..." : "确认购买"}
                </button>
              </div>
            </form>
          </div>
        </div>
      )}

      {/* ==================== Edit Modal ==================== */}
      {editingBook && (
        <div
          className="animate-modal-backdrop fixed inset-0 z-40 flex items-center justify-center bg-[#0E1917]/48 p-4"
          onClick={(e) => {
            if (e.target === e.currentTarget) setEditingBook(null);
          }}
        >
          <div className="animate-modal-card w-full max-w-lg overflow-hidden rounded-2xl border border-[#E5DCC9] bg-[#FDFBF6] shadow-2xl">
            <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-white/80 px-6 py-4">
              <h3 className="font-serif-display text-base font-semibold text-[#132220]">
                编辑图书信息
              </h3>
              <button
                type="button"
                onClick={() => setEditingBook(null)}
                className="rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
              >
                <X className="h-4 w-4" />
              </button>
            </div>
            <form onSubmit={handleEditSubmit} noValidate className="space-y-4 p-6">
              <div className="grid gap-3.5 sm:grid-cols-2">
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">ISBN</label>
                  <input
                    type="text"
                    required
                    value={editIsbn}
                    onChange={(e) => {
                      setEditIsbn(e.target.value);
                      setEditErrors((prev) => {
                        const next = { ...prev };
                        delete next.isbn;
                        return next;
                      });
                    }}
                    className={`w-full rounded-xl border px-3.5 py-2 font-mono text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(editErrors.isbn))}`}
                  />
                  {editErrors.isbn && <p className="mt-1 text-xs text-rose-600">{editErrors.isbn}</p>}
                </div>
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">
                    定价（元）
                  </label>
                  <input
                    type="text"
                    required
                    value={editPrice}
                    onChange={(e) => {
                      setEditPrice(e.target.value);
                      setEditErrors((prev) => {
                        const next = { ...prev };
                        delete next.price;
                        return next;
                      });
                    }}
                    placeholder="例如：59.90"
                    className={`w-full rounded-xl border px-3.5 py-2 font-mono text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(editErrors.price))}`}
                  />
                  {editErrors.price && <p className="mt-1 text-xs text-rose-600">{editErrors.price}</p>}
                </div>
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">书名</label>
                <input
                  type="text"
                  value={editName}
                  onChange={(e) => {
                    setEditName(e.target.value);
                    setEditErrors((prev) => {
                      const next = { ...prev };
                      delete next.name;
                      return next;
                    });
                  }}
                  placeholder="例如：Introduction_to_Algorithms"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(editErrors.name))}`}
                />
                {editErrors.name && <p className="mt-1 text-xs text-rose-600">{editErrors.name}</p>}
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">作者</label>
                <input
                  type="text"
                  value={editAuthor}
                  onChange={(e) => {
                    setEditAuthor(e.target.value);
                    setEditErrors((prev) => {
                      const next = { ...prev };
                      delete next.author;
                      return next;
                    });
                  }}
                  placeholder="例如：Cormen"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(editErrors.author))}`}
                />
                {editErrors.author && <p className="mt-1 text-xs text-rose-600">{editErrors.author}</p>}
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">
                  主题标签（多个标签用 | 分隔）
                </label>
                <input
                  type="text"
                  value={editKeywords}
                  onChange={(e) => {
                    setEditKeywords(e.target.value);
                    setEditErrors((prev) => {
                      const next = { ...prev };
                      delete next.keywords;
                      return next;
                    });
                  }}
                  placeholder="例如：algorithms|classic|cs"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(editErrors.keywords))}`}
                />
                {editErrors.keywords && (
                  <p className="mt-1 text-xs text-rose-600">{editErrors.keywords}</p>
                )}
              </div>

              <div className="flex justify-end gap-2 pt-2">
                <button
                  type="button"
                  onClick={() => setEditingBook(null)}
                  className="rounded-xl border border-[#DBD0BC] bg-white px-4 py-2 text-sm text-stone-700 hover:bg-stone-50"
                >
                  取消
                </button>
                <button
                  type="submit"
                  disabled={submitting}
                  className="rounded-xl bg-[#132220] px-5 py-2 text-sm font-medium text-[#F5DFB0] shadow-sm transition hover:bg-[#1E3531] active:scale-[0.98] disabled:opacity-50"
                >
                  {submitting ? "正在保存..." : "保存修改"}
                </button>
              </div>
            </form>
          </div>
        </div>
      )}

      {/* ==================== Import Modal ==================== */}
      {importingBook && (
        <div
          className="animate-modal-backdrop fixed inset-0 z-40 flex items-center justify-center bg-[#0E1917]/48 p-4"
          onClick={(e) => {
            if (e.target === e.currentTarget) setImportingBook(null);
          }}
        >
          <div className="animate-modal-card w-full max-w-md overflow-hidden rounded-2xl border border-[#E5DCC9] bg-[#FDFBF6] shadow-2xl">
            <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-white/80 px-6 py-4">
              <h3 className="font-serif-display text-base font-semibold text-[#132220]">
                采购入库
              </h3>
              <button
                type="button"
                onClick={() => setImportingBook(null)}
                className="rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
              >
                <X className="h-4 w-4" />
              </button>
            </div>
            <form onSubmit={handleImportSubmit} noValidate className="space-y-4 p-6">
              <div className="rounded-xl border border-[#E9E0CE] bg-white p-4">
                <div className="font-serif-display text-base font-semibold text-[#132220]">
                  《{importingBook.name || "未命名图书"}》
                </div>
                <div className="mt-1 flex items-center justify-between text-xs text-stone-500">
                  <span className="font-mono">ISBN {importingBook.isbn}</span>
                  <span>当前在架 {importingBook.stock} 册</span>
                </div>
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">入库册数</label>
                <input
                  type="text"
                  inputMode="numeric"
                  required
                  value={importQuantity}
                  onChange={(e) => {
                    setImportQuantity(e.target.value);
                    setImportErrors((prev) => {
                      const next = { ...prev };
                      delete next.quantity;
                      return next;
                    });
                  }}
                  className={`w-full rounded-xl border px-3.5 py-2.5 text-sm tabular-nums focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(importErrors.quantity))}`}
                />
                {importErrors.quantity && (
                  <p className="mt-1 text-xs text-rose-600">{importErrors.quantity}</p>
                )}
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">
                  本批采购总价（元）
                </label>
                <input
                  type="text"
                  required
                  value={importTotalCost}
                  onChange={(e) => {
                    setImportTotalCost(e.target.value);
                    setImportErrors((prev) => {
                      const next = { ...prev };
                      delete next.totalCost;
                      return next;
                    });
                  }}
                  placeholder="例如：320.00"
                  className={`w-full rounded-xl border px-3.5 py-2.5 font-mono text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(importErrors.totalCost))}`}
                />
                {importErrors.totalCost && (
                  <p className="mt-1 text-xs text-rose-600">{importErrors.totalCost}</p>
                )}
              </div>

              <div className="flex justify-end gap-2 pt-1">
                <button
                  type="button"
                  onClick={() => setImportingBook(null)}
                  className="rounded-xl border border-[#DBD0BC] bg-white px-4 py-2 text-sm text-stone-700 hover:bg-stone-50"
                >
                  取消
                </button>
                <button
                  type="submit"
                  disabled={submitting}
                  className="rounded-xl bg-gradient-to-r from-[#B78231] to-[#C99746] px-5 py-2 text-sm font-semibold text-white shadow-sm transition hover:brightness-105 active:scale-[0.98] disabled:opacity-50"
                >
                  {submitting ? "正在入库..." : "确认入库"}
                </button>
              </div>
            </form>
          </div>
        </div>
      )}

      {/* ==================== Create Book Modal ==================== */}
      {createOpen && (
        <div
          className="animate-modal-backdrop fixed inset-0 z-40 flex items-center justify-center bg-[#0E1917]/48 p-4"
          onClick={(e) => {
            if (e.target === e.currentTarget) setCreateOpen(false);
          }}
        >
          <div className="animate-modal-card w-full max-w-lg overflow-hidden rounded-2xl border border-[#E5DCC9] bg-[#FDFBF6] shadow-2xl">
            <div className="flex items-center justify-between border-b border-[#EAE1CF] bg-white/80 px-6 py-4">
              <h3 className="font-serif-display text-base font-semibold text-[#132220]">
                新增馆藏图书
              </h3>
              <button
                type="button"
                onClick={() => setCreateOpen(false)}
                className="rounded-lg p-1.5 text-stone-400 hover:bg-stone-100 hover:text-stone-700"
              >
                <X className="h-4 w-4" />
              </button>
            </div>
            <form onSubmit={handleCreateSubmit} noValidate className="space-y-4 p-6">
              <div className="grid gap-3.5 sm:grid-cols-2">
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">
                    ISBN（必填）
                  </label>
                  <input
                    type="text"
                    required
                    value={newIsbn}
                    onChange={(e) => {
                      setNewIsbn(e.target.value);
                      setCreateErrors((prev) => {
                        const next = { ...prev };
                        delete next.isbn;
                        return next;
                      });
                    }}
                    placeholder="例如：978-7-111-12345-6"
                    className={`w-full rounded-xl border px-3.5 py-2 font-mono text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(createErrors.isbn))}`}
                  />
                  {createErrors.isbn && (
                    <p className="mt-1 text-xs text-rose-600">{createErrors.isbn}</p>
                  )}
                </div>
                <div>
                  <label className="mb-1.5 block text-xs font-medium text-stone-700">
                    定价（元，选填）
                  </label>
                  <input
                    type="text"
                    value={newPrice}
                    onChange={(e) => {
                      setNewPrice(e.target.value);
                      setCreateErrors((prev) => {
                        const next = { ...prev };
                        delete next.price;
                        return next;
                      });
                    }}
                    placeholder="例如：68.00"
                    className={`w-full rounded-xl border px-3.5 py-2 font-mono text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(createErrors.price))}`}
                  />
                  {createErrors.price && (
                    <p className="mt-1 text-xs text-rose-600">{createErrors.price}</p>
                  )}
                </div>
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">书名</label>
                <input
                  type="text"
                  value={newName}
                  onChange={(e) => {
                    setNewName(e.target.value);
                    setCreateErrors((prev) => {
                      const next = { ...prev };
                      delete next.name;
                      return next;
                    });
                  }}
                  placeholder="例如：Clean_Code"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(createErrors.name))}`}
                />
                {createErrors.name && (
                  <p className="mt-1 text-xs text-rose-600">{createErrors.name}</p>
                )}
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">作者</label>
                <input
                  type="text"
                  value={newAuthor}
                  onChange={(e) => {
                    setNewAuthor(e.target.value);
                    setCreateErrors((prev) => {
                      const next = { ...prev };
                      delete next.author;
                      return next;
                    });
                  }}
                  placeholder="例如：Robert_Martin"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(createErrors.author))}`}
                />
                {createErrors.author && (
                  <p className="mt-1 text-xs text-rose-600">{createErrors.author}</p>
                )}
              </div>

              <div>
                <label className="mb-1.5 block text-xs font-medium text-stone-700">
                  主题标签（多个标签用 | 分隔）
                </label>
                <input
                  type="text"
                  value={newKeywords}
                  onChange={(e) => {
                    setNewKeywords(e.target.value);
                    setCreateErrors((prev) => {
                      const next = { ...prev };
                      delete next.keywords;
                      return next;
                    });
                  }}
                  placeholder="例如：cs|software|classic"
                  className={`w-full rounded-xl border px-3.5 py-2 text-sm focus:ring-2 focus:outline-none ${inputBorderClass(Boolean(createErrors.keywords))}`}
                />
                {createErrors.keywords && (
                  <p className="mt-1 text-xs text-rose-600">{createErrors.keywords}</p>
                )}
              </div>

              <div className="flex justify-end gap-2 pt-2">
                <button
                  type="button"
                  onClick={() => setCreateOpen(false)}
                  className="rounded-xl border border-[#DBD0BC] bg-white px-4 py-2 text-sm text-stone-700 hover:bg-stone-50"
                >
                  取消
                </button>
                <button
                  type="submit"
                  disabled={submitting}
                  className="rounded-xl bg-gradient-to-r from-[#B78231] to-[#C99746] px-5 py-2 text-sm font-semibold text-white shadow-sm transition hover:brightness-105 active:scale-[0.98] disabled:opacity-50"
                >
                  {submitting ? "正在上架..." : "确认上架"}
                </button>
              </div>
            </form>
          </div>
        </div>
      )}
    </div>
  );
}
