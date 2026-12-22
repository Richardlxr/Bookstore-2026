# 项目进度日志（PROGRESS）

> 本文档用于持续记录 Bookstore-2026 的阶段完成情况、当前进行中事项与下一步计划，方便跨会话协作与进度回溯。

**最后更新**：`2026-12-22`

---

## 当前焦点（In Progress）

- **纯 C++ 核心系统 + 全部 4 项计划 Bonus（`10.0 / 10.0 pts`）已全量落地并全绿**：
  - 核心主体 + 全部 Bonus 保持 **161 / 161 单元测试**、**12 / 12 集成测试**、**5 / 5 HTTP 契约测试**、**209 / 209 公开 E2E 测试（100 / 100 分）** 与 OJ 离线 Release / Server Release 构建全通（运行期 14 文件 `≤ 20`）；
  - GUI 前端 Bonus（`5.5 pts`）：定稿 [api/openapi.yaml](../api/openapi.yaml)（18 路由 / 30 Schema）、落地跨平台 `backend/server/` HTTP/JSON 适配层与 Electron + Vite + React + TypeScript（Project References）桌面端及内置实时 HTTP 监视器，并补齐 [系统安装手册.md](./系统安装手册.md)、[用户手册.md](./用户手册.md) 与 [frontend/README.md](../frontend/README.md)；
  - Validator Bonus（`1.5 pts`）：新增单头文件 C++20 模板模块 [backend/include/validator/expect.h](../backend/include/validator/expect.h)（`namespace validation`）与 **12 / 12** `ExpectTest` 契约单测及编译期概念校验；
  - UTF-8 中文输入验证 Bonus（`1.5 pts`）：新增手写 UTF-8 / Unicode 18.0.0 模块 [backend/include/utf-8/utf-8.h](../backend/include/utf-8/utf-8.h) + [backend/src/utf-8/utf-8.cpp](../backend/src/utf-8/utf-8.cpp) 并接入 `bookstore::validator`，同步完成 Electron 前端中文表单校验与示例适配；
  - Cache 缓存 Bonus（`1.5 pts`）：新增写回式定容 LRU 缓存模块 [backend/include/database/lru_cache.h](../backend/include/database/lru_cache.h) + [lru_cache.tpp](../backend/include/database/lru_cache.tpp)（默认 128 块）并无缝接入 `BlockList`（7 组 `DataBase` 一次性受益），补齐 **17 项** `LRUCacheTest`、扩充 `BlockListTest` 至 **19 项**（含 >128 块淘汰与重开持久化）及 `FileManagerTest` 至 **8 项**（含 `file_end()` 与 `write()` 边界）；Debug + ASan/UBSan 下 209 组 E2E 耗时由 `42.4s` 降至 **`14.27s`**（约 **3×** 提速），同步升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.10` 并刷新 [总体设计图.drawio](./总体设计图.drawio) 与 SVG。
- **下一阶段路线**：完成最终 OJ 评测提交与 Linux CI 复核，准备 `2027-01-02` Code Review 讲解与 GUI 现场演示。

---

## 里程碑总览

| 截止日期 | 里程碑 | 状态 | 备注 |
| --- | --- | :---: | --- |
| `2026-12-03` | 仓库初始化、工程基建与 CI 搭建 | ✅ 已完成 | CMake/Presets、clang-format、GitHub Actions、GoogleTest/CTest 骨架、GUI/OpenAPI 占位 |
| `2026-12-08` | **需求分析文档检查** | ✅ 已完成 | `v0.1` 按期基线化并完成检查 |
| `2026-12-09` | 对齐《标准要求文档》，启动《总体设计文档》 | ✅ 已对齐 | 已同步 [标准要求.md](./标准要求.md)（含 `12.14` 上游金额格式更新）与 [bonus.md](./bonus.md)，[需求分析文档.md](./需求分析文档.md) 升级至 `v1.2`；209 个公开测试点本地解压至 `testcases/`（已 gitignore） |
| `2026-12-15` | 中期检查（总体设计文档 + 主体构思） | ✅ 已完成 | [总体设计文档.md](./总体设计文档.md) 已持续同步至 `v1.5` 并与当前代码契约对齐，核心主体均已落地过测 |
| `2026-12-19` | 通过前置作业评测（外存块状链表） | ✅ 已完成 | `FileManager` / `BlockList` / `DataBase` 均已完成（含 `size()` 与双向 `Iterator`），通过 24/24 单元测试及 OJ 全绿验证 |
| `2026-12-31` | 通过主评测（公开 + 非公开）及 Bonus 交付 | ✅ 全部 `10.0 / 10.0` Bonus 已落地待终评 | 核心 **161 单测 + 12 集成 + 5 HTTP 契约 + 209/209 E2E** 全绿；GUI（`5.5`）、Validator（`1.5`）、UTF-8（`1.5`）、Cache（`1.5`）全部完成，待 OJ 终提交验证 |
| `2027-01-02` | Code Review | ⏳ 待开始 | 保持原子提交、统一风格与 `< 5 MiB` 仓库体积（当前 `.git` + 源码约 `3.4 MiB`） |

---

## 已完成事项（Done）

- **工程与 CI 基建（`2026-12-03` – `2026-12-04`）**
  - 完成根与后端 `CMakeLists.txt`、`CMakePresets.json`（支持 Release `./code`、Debug+Sanitizers、Profiling 符号、可选 Server 与 GoogleTest/CTest）；
  - 完成 `.clang-format`、`.gitignore`（含 `*.drawio.bkp`、`testcases/`、`.codegraph/`）、`.github/workflows/ci.yml`（仓库体积、格式、Linux GCC 构建与测试）；
  - 搭好 `backend/include/{database,bookstore}`、`backend/src/{database,bookstore}`、`backend/{cli,server,test}`、`api/openapi.yaml`、`frontend/` 目录骨架。
- **需求分析文档 `v0.1` → `v1.0` 定稿（`2026-12-04` – `2026-12-09`）**
  - 完成并按 [标准要求.md](./标准要求.md) 全面对齐 [需求分析文档.md](./需求分析文档.md)（`v1.0`）：量化 `{7}/{3}/{1}/{0}` 权限与 `root/sjtu` 初始化，补全 `passwd`/`delete`/`select`/`show finance` 及会话栈逐层选书隔离，精确化数据词典字符集/长度/默认值与 17 条 CLI 标准文法，`Q-01 ~ Q-08` 全部收敛；
  - 同步重绘 3 份可编辑 draw.io 源文件与 7 张轻量 SVG（`docs/assets/` 共 `312 KB`）。
- **总体设计前期构思沉淀（`2026-12-05` – `2026-12-09`）**
  - 早期构思已全部吸收收敛至 [总体设计文档.md](./总体设计文档.md)（原草稿笔记已于 `2026-12-18` 清理）：单 `Parser` + `validator`、共享 `SessionContext`、解耦领域 Manager、RAII 存储引擎分层、`BlockList` 块内升序与逻辑/物理分离不变量及 Bonus 扩展插槽。
- **磁盘存储引擎核心层实现与全量单测（`2026-12-06` – `2026-12-10`）**
  - **`FileManager`**（`backend/include/database/filemanager.{h,tpp}`、`backend/src/database/filemanager.cpp`）：完成 RAII 二进制文件管理、自动建父目录与打开校验、`size`/`append`/`read`/`write`，`FileManagerTest` **6/6 通过**；
  - **`BlockList<KEY, VALUE, CAPACITY>`**（`backend/include/database/blocklist.{h,tpp}`）：完成一键多值有序外存块状链表全套接口（初始化、元数据持久化与析构刷盘、`insert`、`exist`、`find`、`split`、`erase`、`merge`、`modify`、`size`、`Iterator` 及 `begin`/`end`），`BlockListTest` **9/9 通过**；
  - **`DataBase<KEY, VALUE, CAPACITY>`**（`backend/include/database/database.{h,tpp}`）：完成单逻辑路径前缀自动派生 `.metadata`/`.data` 的高层模板封装（含 `size`、`begin`/`end` 透传），`DataBaseTest` **3/3 通过**；
  - 全部 **18/18** 单元测试在 Debug + ASan/UBSan 下通过，`clang-format` 与 Release `./code` 构建均通过。
- **需求边界定案、总体设计定稿与业务目录建档（`2026-12-10` – `2026-12-11`）**
  - 结合全部 209 组公开测试点完成 [需求分析文档.md](./需求分析文档.md)（`v1.1`）第 9.2 节边界定案；
  - 完成 [总体设计文档.md](./总体设计文档.md)（`v1.1`）定稿，敲定 `D-01 ~ D-07`（单 `Parser` + `SessionContext` 统一鉴权 + 三领域 Manager + `main()` 引用装配 + 全量 7 组 `DataBase` 14 文件布局 + `241` 字节 UTF-8 预留 + `int64_t` 定点数分 + `./data` 默认数据目录）；
  - 更新 `.gitignore` 忽略运行期数据目录与数据文件，将 CTest E2E 测试改为显式 opt-in 开关（`BOOKSTORE_ENABLE_E2E_TESTS`，默认 `OFF`），并按总体设计文档建好 `backend/include/bookstore/`（7 个头文件）与 `backend/src/bookstore/`（5 个源文件）骨架。

- **总体设计图表 SVG 重构与核心领域类型落地（`2026-12-12`）**
  - 使用 draw.io 重构 [总体设计文档.md](./总体设计文档.md)（`v1.2`）全部 4 张图表（分层架构图、命令执行时序图、系统功能结构图、核心类关系图），沉淀多页源文件 [总体设计图.drawio](./总体设计图.drawio) 并导出 4 张轻量 SVG（`docs/assets/hld-*.svg` 共 `160 KB`）；
  - 完成 `backend/include/bookstore/types.h` 核心领域类型定义（`Privilege`、`BehaviorType`、`Command`、`FixedStr<N>`、`UserId`/`Password`/`Isbn`/`BookName`/`Author`/`Keyword`、`Money`、`AccountRecord`、`BookInfo`、`TransactionInfo`、`Log`、数据库类型别名及全量 `trivially_copyable` 静态断言），新增 `backend/test/unit/type_test.cpp` 9 项单测，全量 **27/27** 单元测试在 Debug + ASan/UBSan 下通过。
- **字段校验与词法解析层落地（`2026-12-15`）**
  - 完成 `bookstore::validator` 模块（`backend/include/bookstore/validator.h`、`backend/src/bookstore/validator.cpp`），覆盖整行合法字符、账户字段（`UserID`/`Password`/`Username`/`Privilege`）、图书文本与多段关键词去重/空段校验（`ISBN`/`BookName`/`Author`/`Keyword`），以及 `Quantity`/`Count` 整数与 `Price`/`TotalCost` 定点数（分）词法解析；
  - 新增 `backend/test/unit/validator_test.cpp` 17 项单元测试，全量 **44/44** 单元测试在 Debug + ASan/UBSan 下通过。
- **核心业务层（账户、会话、图书、解析器）实现与全链路集成测试（`2026-12-16` – `2026-12-17`）**
  - 完成 `SessionContext`（嵌套登录栈、逐层选书隔离与 `update_isbn` 联动）与 `AccountManager`（`root/sjtu/{7}` 初始化、`su`/`logout`/`register_account`/`change_password`/`user_add`/`delete_account`），补充 `session_context_test.cpp`（4 项）、`account_manager_test.cpp`（6 项）及 `account_session_test.cpp`（3 项集成测试）；
  - 完成 `BookManager`（`show_book`/`buy_book`/`select_book`/`modify`/`import` 与主表 + 三条辅助索引维护）及 `book_manager_test.cpp`（50 项单元测试），并在 `types.h` 中统一区分 `Keyword`（单关键词）与 `Keywords`（`|` 拼接串）及补齐 `split_keywords`、`format_money`、`FixedStr::operator<<`；
  - 完成 `Parser` 账户与图书命令全链路接入，新增非日志全栈集成测试 `bookstore_workflow_test.cpp`（6 项场景，含跨重启持久化与文件数 `<= 20` 检查），全量 **113 / 113** 测试在本地 Debug + ASan/UBSan 与 Linux GCC CI 全绿（修复 `book_manager.cpp` `<algorithm>` 头文件可移植性）。
- **上游规范同步、文档基线对齐与 CLI I/O 解耦重构（`2026-12-18`）**
  - 同步 fork 上游 `ACMClassCourse-2026/Bookstore-2026`（`2026-12-14` `ca97ffb`）金额输入校验澄清至 [标准要求.md](./标准要求.md)；
  - 升级 [需求分析文档.md](./需求分析文档.md) 至 `v1.2`，升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.4` 并同步更新 [总体设计图.drawio](./总体设计图.drawio) 与导出 SVG，清理过时的总体设计草稿笔记与残留 `.drawio.bkp` 备份；
  - 完成 `BookManager` / `Parser` CLI I/O 解耦重构：`BookManager::show_book` 返回 `std::vector<BookInfo>`、`buy_book` 返回 `Money` 并移除 `<iostream>` 依赖；`Parser` 注入 `std::istream&`/`std::ostream&`（默认 `std::cin`/`std::cout`）、移除未使用的 `SessionContext&` 并收口全部 CLI 格式化输出，更新单测与集成测试至 **114 / 114** 全通。

- **双向迭代器、单路径前缀收敛、财务全链路贯通与 209/209 公开 E2E 全通（`2026-12-19`）**
  - 为 `BlockList::Iterator` 补充前置/后置自减（`--it` / `it--`），新增 `BlockListTest` 5 项自减边界单测与 `DataBaseTest` 1 项正逆遍历冒烟测（存储引擎单测增至 24/24）；
  - 将 `BookManager` / `LogManager` 构造收敛为单逻辑路径前缀自动派生后缀，更新对应 Doxygen 注释与 4 份测试夹具；
  - 完成 `backend/cli/main.cpp` 入口装配（`data/account`、`data/book`、`data/log`）、`types.h` 的 `FinanceLog`/`FinanceDatabase`、`LogManager::record_finance`/`show_finance`，并接入 `BookManager::buy_book`/`import` 与 `Parser::show_finance`/`tourist_register`；
  - 在 `dev` preset 启用 CTest E2E 注册（`BOOKSTORE_ENABLE_E2E_TESTS=ON`），全量 **120 / 120** 单元与集成测试及 **209 / 209 公开 E2E 测试（100 / 100 分）** 在 Debug+ASan 与 Release 下全通，并同步升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.5`。

- **双表日志系统重构、全量操作埋点、🎗️ 报表落地与 HLD `v1.6` 同步（`2026-12-19`）**
  - 收敛日志存储为 `finance_db_`（`FinanceLog`，合并替代原冗余的 `TransactionInfo`/`TransactionDatabase`）与 `operation_db_`（`Log`）两张只追加外存表（实际落盘共 14 个文件 `≤ 20`），修复 `operation_db_path_` 派生路径拼写及 `show_finance(std::nullopt)` 空表边界、`Parser::show_finance` 写死 `std::cout` 与 `format_money` 负数格式化问题；
  - `LogManager` 提取内部全表有序读取 `load_all_finance_logs()` / `load_all_operation_logs()` 供三类 `{7}` 报表复用：`show_log()` 返回全角色有序操作日志 + 全量财务明细（`SystemLog`），`report_finance()` 汇总收支/净盈利/笔数与明细（`FinanceReport`），`report_employee()` 严格过滤 `{3}` 员工并按 `operator_id` 升序分组（`EmployeeReport`）；彻底解耦 `<ostream>` 依赖，CLI 排版收口至 `Parser`；
  - 完成 `AccountManager`（6 类）与 `BookManager`（4 类）全部 10 种 `BehaviorType` 埋点（`SU`/`LOGOUT` 在变更登录栈前捕获执行者与权限）；
  - 新增 `LogManagerTest`（7 项单测）、同步扩展 `TypesTest`（10 项）与 `BookstoreWorkflowIntegrationTest`（8 项全链路日志/财务集成测），CTest 全量 **130 / 130**（118 单测 + 11 集成测 + 209/209 E2E）在 Debug+ASan/UBSan 与 Release 下全绿；升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.6` 并同步刷新 [总体设计图.drawio](./总体设计图.drawio) 与轻量 SVG。

- **跨平台前后端分离 GUI 前端（Electron + OpenAPI，5.5 pts）与双手册交付（`2026-12-20`）**
  - **薄只读核心查询接口**：为 `SessionContext` 补充 `session_state() const`、为 `AccountManager` 补充 `list_accounts()`（`{7}`）及对应 Doxygen 注释，补齐 2 项单元测试（单测总数增至 **120 / 120**）；
  - **OpenAPI 3.0.3 契约与类型生成**：完成 [api/openapi.yaml](../api/openapi.yaml)（18 条路由、30 个 Schema，通过官方 `openapi-generator-cli validate` 零告警校验），通过 `openapi-typescript` 自动生成 [frontend/src/api/schema.d.ts](../frontend/src/api/schema.d.ts)；
  - **跨平台 C++ HTTP 适配层（`backend/server/`）**：落地 `dto_json.{h,cpp}`（严格剥离 `password`、金额同时输出整数分与两位小数串）、`http_server.{h,cpp}`（单锁串行化、幂等 CORS 防重复头、`BookStoreError` → HTTP 状态码映射、Windows `DELETE` 宏防护、优雅关闭 ~84 ms）与 `main.cpp`（`--host`/`--port`/`--data-dir` 与 `BOOKSTORE_SERVER_READY` 就绪信号）；在 `BOOKSTORE_BUILD_SERVER=ON` 时以 `FetchContent` 引入 `nlohmann/json` (`v3.11.3`) + `cpp-httplib` (`v0.18.3`)，新增 `server-release` 与 `server` 测试 preset；落地 `backend/test/server/http_server_test.cpp` **4 / 4** HTTP 契约集成测试全绿；
  - **跨平台 Electron 桌面端（`frontend/`）**：基于 Electron + Vite + React + TypeScript（Project References：`tsconfig.json` → `tsconfig.app.json` + `tsconfig.electron.json`）+ Tailwind + `openapi-fetch` 完成跨平台子进程托管（`electron/backend.ts` 实测启动 `417 ms`、优雅关闭 `105 ms`，并在 `package.json` 通过 `overrides.yauzl` 兼容 Node 24.16+/26+）；打磨产品化品牌界面 **「墨韵书局 · Folio Bookstore」**（60 FPS 3D 精装书开卷登录、3D 书架卡片/列表双视图、弹簧滑动导航、全站前端前置校验防止建空书与中文化报错提示、保留可折叠实时 HTTP 交互监视器）；
  - **配套文档同步**：编写 [系统安装手册.md](./系统安装手册.md)、[用户手册.md](./用户手册.md) 与 [frontend/README.md](../frontend/README.md)，并将 [总体设计文档.md](./总体设计文档.md) 升级至 `v1.7`。
- **通用 C++20 链式参数校验器 Validator Bonus（`1.5 pts`，`2026-12-21`）**
  - **独立单头文件实现**：新建 [backend/include/validator/expect.h](../backend/include/validator/expect.h)（采用独立 `namespace validation` 与 `detail` 子命名空间，避免与 `bookstore::validator` 发生遮蔽），实现公开异常 `ValidationError`、`detail::Validator<T>` 与 `validation::expect(data)`，完整覆盖 `ge`/`le`/`toBe(v)`、变参折叠表达式 `toBeOneOf`、持续生效的 `Not()` 与自引用无括号连词 `And`/`Or`/`but`、`toBe<U>()` 编译期 `std::is_base_of_v` 拦截 + 运行期 `dynamic_cast`，以及通过 `detail::is_basic_string<T>` + C++20 `requires` 严格限定于 `std::basic_string<CharT, Traits, Alloc>` 的 `toBeConsistedOf`/`toMatch`；
  - **全量契约验证与文档对齐**：新增 [backend/test/unit/expect_test.cpp](../backend/test/unit/expect_test.cpp)（12 组运行期单测 + C++20 `concept` 编译期静态断言，并通过全部负向编译期探针验证），单元测试增至 **132 / 132** 全绿，同步升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.8`。
- **UTF-8 中文输入验证 Bonus（`1.5 pts`，`2026-12-21`）与 GUI 前端中文全栈适配**
  - **手写 UTF-8 与 Unicode 18.0.0 校验模块**：新增声明/实现分离的 [backend/include/utf-8/utf-8.h](../backend/include/utf-8/utf-8.h) 与 [backend/src/utf-8/utf-8.cpp](../backend/src/utf-8/utf-8.cpp)（`namespace utf_8`），手写 1~4 字节 UTF-8 前缀/续字节解包与 RFC 3629 过长编码/UTF-16 代理区/超 `U+10FFFF` 拦截，覆盖 Unicode 18.0.0 全部 Han Ideographs 区块（含 Ext G「𰻝」`U+30EDD` 与 Ext J `U+323B0..U+3347F`）及 5 个允许符号（`·`、`—`、`（`、`）`、`：`）；
  - **接入核心业务校验**：更新 [backend/src/bookstore/validator.cpp](../backend/src/bookstore/validator.cpp) 与 [validator.h](../backend/include/bookstore/validator.h) 注释（`is_valid_line` 过滤控制字符，`is_valid_book_text` 拒绝空格与 `\0` 并按 Unicode 字符数限制 `≤ 60`，直接复用预留的 `FixedStr<241>` 零磁盘布局变动；账户字段与 `ISBN` 保持纯 ASCII）；
  - **前端同步适配与全栈测试**：同步升级 [frontend/src/utils/validation.ts](../frontend/src/utils/validation.ts)（按码点计数校验 Unicode 18.0 汉字与 5 符号）、[frontend/src/api/client.ts](../frontend/src/api/client.ts) 与 [frontend/src/pages/BooksPage.tsx](../frontend/src/pages/BooksPage.tsx) 中文占位示例；新增 [backend/test/unit/utf8_test.cpp](../backend/test/unit/utf8_test.cpp)（5 组单测）、扩充 [validator_test.cpp](../backend/test/unit/validator_test.cpp)、新增 `ChineseUtf8CatalogWorkflowAndPersistence` 集成测与 `ChineseUtf8BooksAndPercentEncodedQueries` HTTP 契约测，全量 **137 单测 + 12 集成 + 5 HTTP 契约 + 209/209 公开 E2E** 全绿，同步更新 [用户手册.md](./用户手册.md) 与 [总体设计文档.md](./总体设计文档.md)（`v1.9`）。

- **写回式 LRU 块缓存 Bonus（`1.5 pts`，`2026-12-22`）—— 达成 `10.0 / 10.0 pts` 满分 Bonus**
  - **通用写回缓存模块**：新增声明与实现分离的 [backend/include/database/lru_cache.h](../backend/include/database/lru_cache.h) + [backend/include/database/lru_cache.tpp](../backend/include/database/lru_cache.tpp)（`database::LRUCache<KEY, VALUE>`），基于 `std::list` + `std::unordered_map` 实现 $O(1)$ 均摊查找/提升/淘汰，支持默认容量 `128` 块、`insert(key, value, dirty = false)` 区分干净/脏块、只读 `find` 与标脏 `find_mutable`、`erase`/`discard`/`flush`/`clear` 及析构自动刷盘；
  - **存储引擎无感接入**：在 `BlockList` 中集成 `LRUCache<std::size_t, Block>`（封装 `read_block`/`write_block`/`discard_block`/`write_back`，并在 `flush()` 与 `~BlockList()` 统一刷盘），为 `FileManager` 补充 `file_end()`，全系统 7 组 `DataBase` 一次性受益且业务层零改动；
  - **全量测试与性能实测**：新增 [backend/test/unit/lru_cache_test.cpp](../backend/test/unit/lru_cache_test.cpp)（17 项单测）、扩充 [blocklist_test.cpp](../backend/test/unit/blocklist_test.cpp)（19 项，覆盖 >128 块淘汰、冷热块读写、普通删除/删空、`flush()` 独立快照与析构持久性）及 [file_manager_test.cpp](../backend/test/unit/file_manager_test.cpp)（8 项，含 `file_end()`、`size()`、`write()` 越界与目录隔离）；全量 **161 单测 + 12 集成 + 5 HTTP 契约 + 209/209 公开 E2E** 及 `release`/`server-release` 构建全绿（Debug + ASan/UBSan E2E 由 `42.4s` 降至 **`14.27s`**，约 **3×** 加速）；同步升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.10` 并刷新 [总体设计图.drawio](./总体设计图.drawio) 与轻量 SVG。

---

## 下一步 TODO（Next Up）

1. **[P0 / 终评提交] OJ 主评测与远程 CI 终检**：
   - 确认 GitHub Actions（Linux GCC + 格式 + `< 5 MiB` 体积检查）全绿；
   - 向 OJ 提交最新仓库链接完成公开测试点评测（截止 `2026-12-31 19:00`）。
2. **[P0 / Code Review 备考（`2027-01-02`）] 梳理核心架构与演示链路**：
   - 运行 `cd frontend && npm run dev` 并打开 **HTTP 监视器**，熟记前后端完整链路：`frontend/electron/{main,backend}.ts` → `frontend/electron/preload.ts` → `frontend/src/api/client.ts` → `frontend/src/{App,pages/BooksPage}.tsx` ↔ `backend/server/{http_server,dto_json}.cpp`；
   - 整理 Cache（默认 128 块上限与 3× E2E 提速数据）、UTF-8（Unicode 18.0 手写解析）、Validator（C++20 `requires` 约束）与双表日志系统的关键设计要点，准备助教答辩与 GUI 现场演示。
3. **[P1 / 可选增强]** 可选使用 `profile` preset + `samply` 留存火焰图作为 Cache 优化佐证材料。

---

## 工作日志（Work Log）

| 日期 | 进展摘要 |
| --- | --- |
| `2026-12-03` | 初始化仓库、配置 `.gitignore` / `.clang-format` / CMake / CI 工作流及前后端目录骨架 |
| `2026-12-04` | 补充最小 `main` 入口桩通过 CI 链接检查；建立需求分析文档结构模板 |
| `2026-12-05` | 完成需求分析文档 `v0.1` 定稿（含用例图、业务流图、0/1 层 DFD 共 7 张 SVG）、沉淀总体设计草稿笔记、建立进度日志 |
| `2026-12-06` – `2026-12-08` | 完成 `FileManager` 实现与 6 项单测；启动 `BlockList` 实现并打通 `Initialization` 单测 |
| `2026-12-09` | 同步上游《标准要求》与《Bonus》，升级需求分析文档至 `v1.0` 并重绘全套 7 张 SVG；本地解压公开测试点至 `testcases/`；完成 `BlockList` 的 `Insert`/`Exist`/`Split`/`Merge`/`Erase`/`Modify` 与对应单测，修复 Linux GCC `<cstring>` 可移植性问题 |
| `2026-12-10` | 完成 `BlockList::Find` 与析构刷盘、完善 `FileManager` 自动建父目录、实现 `DataBase` 逻辑路径封装层并补齐全部单测（16/16 全绿）；结合 209 组公开测试点将需求分析文档定案至 `v1.1`；完成总体设计文档 `v1.0` 定稿与 `.gitignore` 数据规则更新 |
| `2026-12-11` | 升级总体设计文档至 `v1.1`（全量 7 组外存统一走 `DataBase`，总文件数 14 ≤ 20）；创建 `backend/{include,src}/bookstore/` 12 个模块骨架并将 E2E 测试改为 opt-in；实现 `BlockList`/`DataBase` 的 `size()` 与 `Iterator`（`begin`/`end`）及对应单测（18/18 全绿）并补全 Doxygen 注释 |
| `2026-12-12` | 使用 draw.io 重构总体设计文档 4 张 SVG 图表（升级至 `v1.2`）；实现 `types.h` 全部核心领域类型与 `FixedStr<N>` 并补齐 9 项单测（全量 **27/27** 通过） |
| `2026-12-15` | 完成 `bookstore::validator`（`validator.{h,cpp}`）全量字段校验与整数/定点数金额解析，新增 `validator_test.cpp` 17 项单测（全量 **44/44** 通过） |
| `2026-12-16` – `2026-12-17` | 完成 `SessionContext`、`AccountManager`、`BookManager` 与 `Parser`（账户/图书命令）实现；统一 `Keyword`/`Keywords` 命名与显式 `{}` 初始化；补齐 50 项 `BookManagerTest`、10 项会话/账户单测及 9 项集成测试（全量 **113/113** 通过），修复 Linux GCC `<algorithm>` 头文件使 CI 全绿 |
| `2026-12-18` | 同步上游 `标准要求.md`（`ca97ffb` 金额输入格式澄清）；升级 SRS 至 `v1.2`、HLD 至 `v1.4` 并更新 draw.io/SVG 架构类图；完成 `BookManager`/`Parser` CLI I/O 解耦与流注入重构，全量测试更新至 **114/114** 通过 |
| `2026-12-19` | 完成 `BlockList::Iterator::operator--` 及 6 项单测；收敛 `BookManager`/`LogManager` 单逻辑路径前缀；完成 `cli/main.cpp` 装配与 `LogManager` 财务全链路并提交 OJ 评测全绿；随后完成双表日志架构重构（`finance_db_` + `operation_db_` 14 文件）、10 类操作埋点、结构化报表 DTO 与 `Parser` 🎗️ 排版输出，新增 `LogManagerTest` 与全链路日志集成测试实现 **129/129** 单元/集成测试与 **209/209（100/100）** 公开 E2E 全通，同步升级 HLD `v1.6` 与 draw.io/SVG |
| `2026-12-20` | 补充 `SessionContext::session_state()` 与 `AccountManager::list_accounts()` 注释及单测（单测增至 **120/120**）；定稿 [api/openapi.yaml](../api/openapi.yaml)（OpenAPI 3.0.3，18 路由 / 30 Schema）并生成 [frontend/src/api/schema.d.ts](../frontend/src/api/schema.d.ts)；落地跨平台 `backend/server/` HTTP 适配层（含幂等 CORS 去重）与 **4/4** HTTP 契约集成测试；落地跨平台 Electron 桌面端「墨韵书局 · Folio Bookstore」（`yauzl` 覆盖兼容 Node 26、60 FPS 3D 开卷登录、书架/列表双视图、弹簧滑动导航、全站前端前置校验与内置 HTTP 实时监视器）；编写 [系统安装手册.md](./系统安装手册.md)、[用户手册.md](./用户手册.md)、[frontend/README.md](../frontend/README.md) 并升级 HLD 至 `v1.7` |
| `2026-12-21` | 完成独立通用 C++20 链式校验器 Validator Bonus（`1.5 pts`）：落地 [backend/include/validator/expect.h](../backend/include/validator/expect.h)（`namespace validation`、`ValidationError`、`detail::Validator<T>`、`expect(...)`、`requires is_basic_string<T>::value` 声明级约束与 Doxygen 注释）与 [backend/test/unit/expect_test.cpp](../backend/test/unit/expect_test.cpp)（12 组单测 + 编译期概念静态断言，全量单测增至 **132/132**，连同 11 集成测、4 HTTP 契约测与 Release `./code` 全绿）；随后完成手写 UTF-8 / Unicode 18.0.0 中文输入验证 Bonus（`1.5 pts`）：落地 `backend/{include,src}/utf-8/utf-8.{h,cpp}`、接入 `bookstore::validator` 并同步适配 Electron 前端中文校验与交互，补齐 `utf8_test.cpp`、中文集成测与第 5 组 HTTP 契约测，全量 **137 单测 + 12 集成 + 5 HTTP 契约 + 209/209 E2E** 全绿，同步升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.9` 并更新 [用户手册.md](./用户手册.md) |
| `2026-12-22` | 完成写回式 LRU 块缓存 Bonus（`1.5 pts`，达成 `10.0 / 10.0 pts` 满分 Bonus）：新增 `backend/include/database/lru_cache.{h,tpp}`（默认 128 块、`insert(..., dirty = false)`、只读 `find` / 标脏 `find_mutable`、`discard`/`flush`/`clear`/析构刷盘）并接入 `BlockList`、为 `FileManager` 补充 `file_end()`；新增/更新 `lru_cache_test.cpp`（17 项）、`blocklist_test.cpp`（19 项，含 >128 块淘汰持久化）与 `file_manager_test.cpp`（8 项），全量 **161 单测 + 12 集成 + 5 HTTP 契约 + 209/209 公开 E2E**（Debug+ASan 提速至 `14.27s`）及 `release`/`server-release` 构建全绿；升级 [总体设计文档.md](./总体设计文档.md) 至 `v1.10` 并同步更新 [总体设计图.drawio](./总体设计图.drawio) 与轻量 SVG |
