# 项目进度日志（PROGRESS）

> 本文档用于持续记录 Bookstore-2026 的阶段完成情况、当前进行中事项与下一步计划，方便跨会话协作与进度回溯。

**最后更新**：`2026-12-15`

---

## 当前焦点（In Progress）

- **核心业务层推进（`SessionContext` → 三领域 Manager → `Parser`）**：已完成 `bookstore::validator`（[validator.h](../backend/include/bookstore/validator.h)、[validator.cpp](../backend/src/bookstore/validator.cpp)）全部词法校验与整数/金额解析及 17 项单测（全量 **44/44 全绿**）；下一步依次实现 `SessionContext`、`LogManager`、`AccountManager`、`BookManager`、`Parser` 与 `cli/main.cpp`。
- **备战 12.15 中期检查与 12.19 前置作业验收**：[需求分析文档.md](./需求分析文档.md)（`v1.1`）与 [总体设计文档.md](./总体设计文档.md)（`v1.2`）图文均已定稿；存储引擎（`FileManager` / `BlockList` / `DataBase`）、核心类型层与字段校验层已通过 **44/44** 单元测试。

---

## 里程碑总览

| 截止日期 | 里程碑 | 状态 | 备注 |
| --- | --- | :---: | --- |
| `2026-12-03` | 仓库初始化、工程基建与 CI 搭建 | ✅ 已完成 | CMake/Presets、clang-format、GitHub Actions、GoogleTest/CTest 骨架、GUI/OpenAPI 占位 |
| `2026-12-08` | **需求分析文档检查** | ✅ 已完成 | `v0.1` 按期基线化并完成检查 |
| `2026-12-09` | 对齐《标准要求文档》，启动《总体设计文档》 | ✅ 已对齐 | 已同步 [标准要求.md](./标准要求.md) 与 [bonus.md](./bonus.md)，[需求分析文档.md](./需求分析文档.md) 升级至 `v1.1`（重绘全套 7 张 SVG，`Q-01 ~ Q-08` 与公开测点边界全部收敛）；209 组公开测试点本地解压至 `testcases/`（已 gitignore） |
| `2026-12-15` | 中期检查（总体设计文档 + 主体构思） | 🟢 文档定稿就绪 | [总体设计文档.md](./总体设计文档.md)（`v1.2`）及 4 张 draw.io SVG 架构图全部定稿，核心模块骨架与 `types.h` 已落地，待 12.15 中期检查 |
| `2026-12-19` | 通过前置作业评测（外存块状链表） | 🟢 实现与单测就绪 | `FileManager` / `BlockList` / `DataBase` 均已完成（含 `size()` 与 `Iterator`）并通过 18/18 单元测试，待正式前置评测验收 |
| `2026-12-31` | 通过主评测（公开 + 非公开）及 Bonus 交付 | ⏳ 待开始 | Bonus 目标：Electron GUI (`5.5`) + Cache (`1.5`) + UTF-8 校验 (`1.5`) + Validator (`1.5`) |
| `2027-01-02` | Code Review | ⏳ 待开始 | 保持原子提交、统一风格与 `< 5 MiB` 仓库体积（当前 `.git` 约 `0.5 MiB`） |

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
  - 梳理并更新 [总体设计草稿笔记.md](./总体设计草稿笔记.md)：Command Pattern、`BookstoreContext` 聚合上下文、解耦领域 Manager + `SessionManager`、RAII 存储引擎分层、`BlockList` 块内升序与逻辑/物理分离不变量及 Bonus 扩展插槽。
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
  - 新增 `backend/test/unit/validator_test.cpp` 17 项单元测试，全量 **44/44** 单元测试在 Debug + ASan/UBSan 下通过，Release `./code` 与 `clang-format` 检查均通过。

---

## 下一步 TODO（Next Up）

1. **[P0 / 12.19]** 针对前置作业评测做压力/边界验证并完成 12.19 前置作业验收。
2. **[P1 / 当前]** 依次实现核心业务模块（`SessionContext`、`LogManager`、`AccountManager`、`BookManager`、`Parser` 与 `cli/main.cpp`）并对接 `testcases/`（`run_tests` / `-DBOOKSTORE_ENABLE_E2E_TESTS=ON`）跑通 E2E 测试。
3. **[P2 / Bonus]** 推进 Cache（1.5）→ UTF-8 中文输入验证（1.5）→ Validator（1.5）→ Server + Electron GUI 前端（5.5）。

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
