# 项目进度日志（PROGRESS）

> 本文档用于持续记录 Bookstore-2026 的阶段完成情况、当前进行中事项与下一步计划，方便跨会话协作与进度回溯。

**最后更新**：`2026-12-10`

---

## 当前焦点（In Progress）

- **撰写《总体设计文档》准备 12.15 中期检查**：基于已对齐的 [需求分析文档.md](./需求分析文档.md)（`v1.0`）与 [总体设计草稿笔记.md](./总体设计草稿笔记.md)，完善模块划分、外存文件布局、类接口契约与关键边界策略。
- **推进前置作业验收与业务层开发**：磁盘存储引擎三层封装（`FileManager` + `BlockList` + `DataBase`）已全部通过单元测试（16/16）；下一步对接 12.19 前置作业评测，并规划顺序流水/日志存储与核心业务模块（`M1~M3`）。

---

## 里程碑总览

| 截止日期 | 里程碑 | 状态 | 备注 |
| --- | --- | :---: | --- |
| `2026-12-03` | 仓库初始化、工程基建与 CI 搭建 | ✅ 已完成 | CMake/Presets、clang-format、GitHub Actions、GoogleTest/CTest 骨架、GUI/OpenAPI 占位 |
| `2026-12-08` | **需求分析文档检查** | ✅ 已完成 | `v0.1` 按期基线化并完成检查 |
| `2026-12-09` | 对齐《标准要求文档》，启动《总体设计文档》 | ✅ 已对齐 | 已同步 [标准要求.md](./标准要求.md) 与 [bonus.md](./bonus.md)，[需求分析文档.md](./需求分析文档.md) 升级至 `v1.0`（重绘全套 7 张 SVG，`Q-01 ~ Q-08` 全部收敛）；公开测试点本地解压至 `testcases/1075/`（已 gitignore） |
| `2026-12-15` | 中期检查（总体设计文档 + 主体构思） | 🔄 进行中 | 基于 [总体设计草稿笔记.md](./总体设计草稿笔记.md) 与已落地的存储引擎设计展开正式文档 |
| `2026-12-19` | 通过前置作业评测（外存块状链表） | 🟢 实现与单测就绪 | `FileManager` / `BlockList` / `DataBase` 均已完成并通过 16/16 单元测试，待正式前置评测验收 |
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
  - **`BlockList<KEY, VALUE, Capacity>`**（`backend/include/database/blocklist.{h,tpp}`）：完成一键多值有序外存块状链表全套接口（初始化、元数据持久化与析构刷盘、`Insert`、`Exist`、`Find`、`Split`、`Erase`、`Merge`、`Modify`），`BlockListTest` **7/7 通过**；
  - **`DataBase<KEY, VALUE, CAPACITY>`**（`backend/include/database/database.{h,tpp}`）：完成单逻辑路径前缀自动派生 `.metadata`/`.data` 的高层模板封装，`DataBaseTest` **3/3 通过**；
  - 全部 **16/16** 单元测试在 Debug + ASan/UBSan 下通过，`clang-format` 与 Release `./code` 构建均通过。

---

## 下一步 TODO（Next Up）

1. **[P0 / 12.15]** 基于 [需求分析文档.md](./需求分析文档.md)（`v1.0`）与 [总体设计草稿笔记.md](./总体设计草稿笔记.md) 正式撰写《总体设计文档》，备战中期检查。
2. **[P0 / 12.19]** 针对前置作业评测做压力/边界验证并完成 12.19 前置作业验收。
3. **[P1 / 后续]** 依次实现顺序流水/日志存储与核心业务模块（`AccountManager`、`SessionManager`、`BookManager`、`FinanceManager`、`LogManager`、`CliParser`）并对接 `testcases/1075/` 跑通 E2E 测试。
4. **[P2 / Bonus]** 推进 Cache（1.5）→ UTF-8 中文输入验证（1.5）→ Validator（1.5）→ Server + Electron GUI 前端（5.5）。

---

## 工作日志（Work Log）

| 日期 | 进展摘要 |
| --- | --- |
| `2026-12-03` | 初始化仓库、配置 `.gitignore` / `.clang-format` / CMake / CI 工作流及前后端目录骨架 |
| `2026-12-04` | 补充最小 `main` 入口桩通过 CI 链接检查；建立需求分析文档结构模板 |
| `2026-12-05` | 完成需求分析文档 `v0.1` 定稿（含用例图、业务流图、0/1 层 DFD 共 7 张 SVG）、沉淀总体设计草稿笔记、建立进度日志 |
| `2026-12-06` – `2026-12-08` | 完成 `FileManager` 实现与 6 项单测；启动 `BlockList` 实现并打通 `Initialization` 单测 |
| `2026-12-09` | 同步上游《标准要求》与《Bonus》，升级需求分析文档至 `v1.0` 并重绘全套 7 张 SVG；本地解压公开测试点至 `testcases/1075/`；完成 `BlockList` 的 `Insert`/`Exist`/`Split`/`Merge`/`Erase`/`Modify` 与对应单测，修复 Linux GCC `<cstring>` 可移植性问题 |
| `2026-12-10` | 完成 `BlockList::Find` 与析构刷盘、完善 `FileManager` 自动建父目录、实现 `DataBase` 逻辑路径封装层并补齐全部单测（`FileManager` 6 + `BlockList` 7 + `DataBase` 3 = **16/16 全绿**） |
