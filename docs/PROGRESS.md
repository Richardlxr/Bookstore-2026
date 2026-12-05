# 项目进度日志（PROGRESS）

> 本文档用于持续记录 Bookstore-2026 的阶段完成情况、当前进行中事项与下一步计划，方便跨会话协作与进度回溯。

**最后更新**：`2026-12-05`

---

## 当前焦点（In Progress）

- **实现磁盘存储引擎（数据库层）**：在 `backend/include/database/` 与 `backend/src/database/` 下自主设计并实现外存存储引擎（泛型一键多值块状链表 + 定长顺序记录引擎 + 底层块 I/O 封装），同步在 `backend/test/unit/` 编写 GoogleTest + ASan 单元测试，为 12.19 前置作业与后续业务模块打底。
- **准备 12.8 需求分析文档检查**：通读复核 [需求分析文档.md](./需求分析文档.md)（`v0.1`），准备迎接助教检查。

---

## 里程碑总览

| 截止日期 | 里程碑 | 状态 | 备注 |
| --- | --- | :---: | --- |
| `2026-12-03` | 仓库初始化、工程基建与 CI 搭建 | ✅ 已完成 | CMake/Presets、clang-format、GitHub Actions、GoogleTest/CTest 骨架、GUI/OpenAPI 占位 |
| `2026-12-08` | **需求分析文档检查** | 🟢 初稿定稿 | `v0.1` 已基线化（含 7 张矢量 SVG 图表与 3 份 `.drawio` 源文件） |
| `2026-12-09` | 对齐《标准要求文档》，启动《总体设计文档》 | ⏳ 待开始 | 拿到标准要求后逐条收敛 `Q-01 ~ Q-08`，并基于 [总体设计草稿笔记.md](./总体设计草稿笔记.md) 编写正式设计文档 |
| `2026-12-15` | 中期检查（总体设计文档 + 主体构思） | ⏳ 待开始 | — |
| `2026-12-19` | 通过前置作业评测（外存块状链表） | 🔄 进行中 | 当前优先攻克 `database` 存储引擎实现与单测 |
| `2026-12-31` | 通过主评测（公开 + 非公开）及 Bonus 交付 | ⏳ 待开始 | Bonus 目标：Electron GUI (`5.5`) + Cache (`1.5`) + UTF-8 校验 (`1.5`) + Validator (`1.5`) |
| `2027-01-02` | Code Review | ⏳ 待开始 | 保持原子提交、统一风格与 `< 5 MiB` 仓库体积 |

---

## 已完成事项（Done）

- **工程与 CI 基建（`2026-12-03` – `2026-12-04`）**
  - 完成根与后端 `CMakeLists.txt`、`CMakePresets.json`（支持 Release `./code`、Debug+Sanitizers、Profiling 符号、可选 Server 与 GoogleTest/CTest）；
  - 完成 `.clang-format`、`.gitignore`（含 `*.drawio.bkp`）、`.github/workflows/ci.yml`（仓库体积、格式、构建检查）；
  - 搭好 `backend/include/{database,bookstore}`、`backend/src/{database,bookstore}`、`backend/{cli,server,test}`、`api/openapi.yaml`、`frontend/` 目录骨架。
- **需求分析文档 `v0.1` 基线（`2026-12-04` – `2026-12-05`）**
  - 完成全 9 节 [需求分析文档.md](./需求分析文档.md)：引言、角色与能力矩阵、用例图、业务流图（总控 + 账户/图书/统计 3 套泳道子流程）、0/1 层数据流图、数据词典（`D1~D4` 含 `D2` 三条辅助倒排索引 + 内存会话栈 `S0`）、功能需求（`M1~M3` / `FR-01 ~ FR-14`）、自设计 CLI 交互契约（`CMD-01 ~ CMD-15`）、非功能约束与 `Q-01 ~ Q-08` 待确认假设清单；
  - 产出 3 份可编辑 draw.io 源文件与 7 张轻量 SVG（`docs/assets/` 共 `272 KB`，仓库总大小 `< 1 MiB`）。
- **总体设计前期构思沉淀（`2026-12-05`）**
  - 梳理并记录 [总体设计草稿笔记.md](./总体设计草稿笔记.md)：Command Pattern（`CliParser -> std::unique_ptr<Statement>`）、`BookstoreContext` 聚合上下文、4 个解耦 `Manager` + `SessionManager`、RAII 存储引擎分层与 Bonus 扩展插槽。

---

## 下一步 TODO（Next Up）

1. **[P0 / 当前]** 设计并实现 `backend/include/database/` 与 `backend/src/database/` 下的磁盘存储引擎（优先块文件 I/O 与一键多值块状链表），配套 `backend/test/unit/` GoogleTest 单测与 ASan/UBSan 验证。
2. **[P1 / 12.08]** 完成需求分析文档最终通读与助教检查。
3. **[P1 / 12.09]** 收到《标准要求文档》后：
   - 逐条核对 [需求分析文档.md](./需求分析文档.md) 第 9 节 `Q-01 ~ Q-08` 并修订至 `v0.2`；
   - 基于 [总体设计草稿笔记.md](./总体设计草稿笔记.md) 正式撰写《总体设计文档》。
4. **[P2 / 后续]** 依次推进：前置作业过测（12.19） → 业务模块（`M1~M3`）与 E2E 测试 → Cache / UTF-8 / Validator Bonus → Server + Electron GUI Bonus。

---

## 工作日志（Work Log）

| 日期 | 进展摘要 |
| --- | --- |
| `2026-12-03` | 初始化仓库、配置 `.gitignore` / `.clang-format` / CMake / CI 工作流及前后端目录骨架 |
| `2026-12-04` | 补充最小 `main` 入口桩通过 CI 链接检查；建立需求分析文档结构模板 |
| `2026-12-05` | 完成需求分析文档 `v0.1` 定稿（含用例图、业务流图、0/1 层 DFD 共 7 张 SVG）、沉淀总体设计草稿笔记、清理临时草图文件并建立本进度日志；切换至数据库存储引擎实现阶段 |
