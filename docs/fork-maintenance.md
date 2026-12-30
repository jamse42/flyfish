# Flyfish Fork 维护指南

本文档记录 `jamse42/flyfish` 相对上游 `CabbirdAP/Cabbird` 的全部固定差异、合并上游时的处理口径、验证方式和正式发布流程。

后续维护本仓库以本文档为主要依据。任何 fork 专属行为变化，都应在同一个提交中同步更新本文档。

## 仓库与当前基线

- 本 fork：`jamse42/flyfish`（`origin`）
- 上游：`CabbirdAP/Cabbird`
- 最近同步的上游基线：`9b4eb82`，上游 main / tag `v1.8.0`（2026-12-29）
- 当前 fork 发布：`v1.8.0`，提交 `2f29974`（合并提交 `6086ba5`）
- Release 地址：<https://github.com/jamse42/flyfish/releases/tag/v1.8.0>
- 根目录 `README.md` 在本 fork 中有意删除，因为仓库不面向外部展示；合并上游时保持删除，不要恢复。

## Fork 专属改动清单

### 1. 外观相关插件解除限制

本 fork 的核心产品差异：外观相关插件恢复可用，并且不做拥有状态限制。

#### AppearanceTools

- 从 `b92cee0^` 恢复了 `plugins/AppearanceTools/` 全部文件。
- `cmake/CabbirdBuiltinPlugins.cmake` 恢复了 `cabbird_add_plugin(AppearanceTools ...)` 目标，位于 `CombatTools` 之后、`ExplorationTools` 之前。
- `plugins/AppearanceTools/manifest.json`：ID `cabbird.appearance-tools`，当前版本 `1.1.0`。

#### DormOutfit

- 保留了 `plugins/DormOutfit/` 源码及全部插件数据。
- 删除了 `plugins/DormOutfit/ARCHIVED.md`。
- `cmake/CabbirdBuiltinPlugins.cmake` 恢复了 `cabbird_add_plugin(DormOutfit ...)` 目标。
- `plugins/DormOutfit/manifest.json`：ID `cabbird.dorm-outfit`，当前版本 `0.1.5`。

#### SpecialDormOutfit

- 插件 ID 仍为 `cabbird.special-dorm-outfit`，发布目录名仍为 `SpecialAppearanceandOpacity`。
- `plugins/SpecialDormOutfit/plugin.cpp`：
  - `kOwnershipLock=false`，关闭已拥有限制。
  - `Allowed()` 改为 `!kOwnershipLock || c.ownership.OwnedKey(key)`。
  - `kEquippedCostumeOnly=true` 暂保留；它只限制商城外观必须在实际穿戴时才处理，不属于持有检测。不要因为关闭了 `kOwnershipLock` 就顺手关闭它。
  - 当前 `kOwnershipLock=false` 的实际效果：
    - `CatalogWork` 中的 `ownership.Poll(r)` 不再执行；
    - 界面不显示“未购买 / 等待同步 / 请进入宿舍”拦截；
    - `ReadSelected` 中的原皮判断被跳过，宿舍外观可直接套用；
    - `ownership_support.hpp` 及 `Register/Bind/Cleanup` 调用暂保留，以减少 diff；后续如要清理死代码，应单独提交并验证。
- 上游 `d9fd040` 加入了源千代商城和服分层显示：`split_opacity.hpp`、`LookSettings` 的 `garmentVisible` / `bowVisible` 与新增 locale key（`option.garment_visible`、`option.bow_visible`），旧 `kimono` 设置自动迁移为两个新开关。本 fork 合并时原样保留上游实现，未触及 `kOwnershipLock` / `kEquippedCostumeOnly`。
- 版本已同步到 `1.2.2`：`manifest.json`、`plugin.cpp` 的 DLL descriptor、`NOTICE`、`README.md` 必须一致。
- `locales/zh-CN.json`、`locales/zh-TW.json` 的 `troubleshooting.help` 已去掉持有和原皮门槛说明。
  - `outfit.requires-owned`、`outfit.awaiting-owned`、`outfit.open-dorm` 仍保留，因为静态分支里的代码仍引用这些 key；若删除对应代码分支，再同步删除 key 并运行 i18n 检查。

#### 宿主加载策略与清理脚本

- `src/plugin/plugin_load_policy.cpp`：
  - 不再拒绝 `cabbird.dorm-outfit` 和 `cabbird.appearance-tools`。
  - 不再对 `cabbird.special-dorm-outfit` 设置最低版本。
  - `cabbird.combat-tools` 最低 `1.2.0` 和 `cabbird.damage-replay` 最低 `1.1.0` 是上游非外观限制，当前保留。
- `cmake/RemoveRetiredPluginPackages.cmake` 清理列表只保留 `SpecialDormOutfit SpecialOutfit`，不要把 `DormOutfit` 或 `AppearanceTools` 加回去。

#### 用户文档

- `docs/user-guide/built-in-plugins.md`：
  - 恢复了 Appearance Tools 的表格行和功能说明段。
  - SpecialDormOutfit 描述去掉“确认拥有后外穿”。
  - “旧插件限制”只保留非外观插件的限制说明。

### 2. 启动器更新检查指向本 fork

- `include/cabbird/launcher/release_update.hpp`：
  - `kReleaseRepository` 为 `jamse42/flyfish`。
  - `kReleasePageUrl` 为 `https://github.com/jamse42/flyfish/releases/latest`。
- 影响范围：
  - 更新检查请求：`https://api.github.com/repos/jamse42/flyfish/releases/latest`
  - 发布页地址
  - `FindRuntimeAsset` 对 `https://github.com/jamse42/flyfish/releases/download/...` 资产前缀的校验
- 发布资产契约必须保持：
  - 运行时包名为 `Cabbird-<version>-runtime.zip`
  - 资产下载 URL 必须位于 `https://github.com/jamse42/flyfish/releases/download/v<version>/` 下
  - GitHub Release API 必须带 `sha256` digest
- 以下地址当前有意保持上游归属，不属于自动更新检查；除非用户明确要求，不要修改：
  - `apps/launcher/main.cpp` 的 `kRepositoryUrl`（About 链接）
  - `config/CONTACT`
  - `include/cabbird/platform_notice.hpp` 的远程公告地址
  - `config/plugin-repositories.json` 的默认插件源
  - 各插件 `NOTICE` 中的上游来源声明

### 3. 文档与仓库展示

- 根目录 `README.md` 已删除，保留删除状态。
- `docs/user-guide/built-in-plugins.md` 是外观插件用户文档的维护位置。
- 本文档 `docs/fork-maintenance.md` 是 fork 维护、合并上游和发布的主要入口。

### 4. 新增 EggChestHud 内建插件

- `plugins/EggChestHud/` 从上游 `plugins/EggHud/` 复制扩展，
插件 ID `cabbird.egg-chest-hud`，当前版本 `1.1.0`。与 EggHud 可同时加载，但会重复标记奇波蛋，建议二选一。
- 功能：沿用 EggHud 的野外奇波蛋标记；新增每日刷新宝箱标记，只读取地图动态刷新列表 `GetObjectsIdByTypeFromRebornPos` 中的 `Chest`、`ChestWooden`、`ChestSilver`、`ChestIron`、`ChestGold`、`ChestEnemies`，排除 `PuzzleChestItem`。每条要求 `GetServerData` 记录 `active && !complete`，位置来自 `GetDynamicData` 的 `pos`（`bornPosition` 优先），不缓存完成状态。
- 同步上游 EggHud 的高级筛选、显示蛋名称与最近目标指引：`egg_options.hpp`、`egg_guide.hpp` 从上游 EggHud 复制到本插件目录，合并上游时同步更新；高级筛选只作用于奇波蛋，宝箱始终显示；「只显示最近目标」在蛋和宝箱中一起选择最近目标；保留「显示野外奇波蛋」「显示每日宝箱」两个开关。
- 共享扩展：`include/cabbird/plugin_support/world_hud.hpp` 保留上游的 `hasFilters` 机制（`DrawControls`、`Select`、`PublishChoices`、`NamedCaption`、`ResetGuide`、`ExtendSchema`、`PrepareLabels`、`LoadSettings`、`SaveSettings`），同时保留 fork 的 `Step`、`DrawSettings`、`initialHeight` 可选钩子，以及 `Mark.chest/type`、`Projected.chest`、`Display.eggs/dailyChests` 和宝箱绘制；EggHud、CaptureBook、EggChestHud 保持各自路径。
- `cmake/CabbirdBuiltinPlugins.cmake` 在 EggHud 之后登记 `EggChestHud` target。
- `docs/user-guide/built-in-plugins.md` 已增加表格行、配置文件行和功能说明。
- 上游 `v1.8.0` 新增的内建插件（`AutoGift`、`ButterflyBatExtermination`）以及 `EquipHelper`、`KiboSkillAuto`、`SpecialDormOutfit`、`SpecialKiboMarkers` 等插件的更新已随合并引入；`cmake/CabbirdBuiltinPlugins.cmake` 中新增 `cabbird_route_common` 静态库并被 `RouteCapture` / `WorkKibo` / `BossKibo` / `KiboSkillAuto` 链接，合并时保持不动。
- 上游合并时保留本插件与共享头扩展；若上游修改 `world_hud.hpp`、`egg_options.hpp` 或 `egg_guide.hpp`，按新接口适配并确认 EggHud、CaptureBook、EggChestHud 三个插件仍可编译。

## 合并上游流程

不要通过 GitHub 网页的 **Sync fork** 直接处理已经分叉且有冲突的分支；不要点击 **Discard commits** 或执行强制同步，避免丢掉 fork 提交。

推荐在本地合并：

```bash
git status --short --branch
git fetch --no-tags https://github.com/CabbirdAP/Cabbird.git main
git merge --no-commit --no-ff FETCH_HEAD
```

发生冲突时先查看列表：

```bash
git status --short
```

已知的冲突热点和处理口径：

| 文件/目录 | 冲突时的处理口径 |
| --- | --- |
| `README.md` | 上游可能修改该文件，本 fork 已删除；解决 modify/delete 时保持删除：`git rm -f README.md`。不要恢复根 README。 |
| `cmake/CabbirdBuiltinPlugins.cmake` | 保留 `AppearanceTools`、`DormOutfit` 与 `EggChestHud` 的 `cabbird_add_plugin(...)` 目标及其库/编译选项；合并上游对其他插件的新增或修改。 |
| `plugins/EggChestHud/` | 保留新增插件；上游修改 `EggHud`、`egg_options.hpp` 或 `egg_guide.hpp` 时不要用上游版本覆盖，按需把蛋扫描修复与筛选/指引更新同步到本插件。 |
| `cmake/RemoveRetiredPluginPackages.cmake` | 保留 `SpecialDormOutfit SpecialOutfit` 清理项，但不要把 `DormOutfit`、`AppearanceTools` 加回；上游新增的其他退役包清理项按需保留。 |
| `src/plugin/plugin_load_policy.cpp` | 保持 `cabbird.dorm-outfit`、`cabbird.appearance-tools` 不被拒绝，`cabbird.special-dorm-outfit` 无最低版本限制；保留上游对 CombatTools / DamageReplay 等非外观插件的限制。若上游重构了该文件，按行为意图重写，不要照抄旧行。 |
| `plugins/SpecialDormOutfit/plugin.cpp` | 保持 `kOwnershipLock=false`、`Allowed` 的 `!kOwnershipLock || ...` 逻辑和 `kEquippedCostumeOnly=true`；若上游改动了 ownership API，按新的 ownership_support 接口适配并保留开关语义。 |
| `plugins/SpecialDormOutfit/manifest.json`、`plugin.cpp` descriptor、`NOTICE`、`README.md` | 修改插件内容时版本保持一致；当前已发布版本为 `1.2.2`。同步更新 README、locales，并运行 i18n / profile 检查。 |
| `plugins/SpecialDormOutfit/split_opacity.hpp` | 上游商城和服分层实现；合并时保留，不在其中加入拥有或穿戴门槛。 |
| `plugins/SpecialDormOutfit/locales/zh-CN.json`、`zh-TW.json` | 保持疑难排解文案不含拥有门槛；禁止中文句号 `。`；不要留下与英文回退不一致的占位符。 |
| `plugins/AppearanceTools/` | 保留恢复后的全部文件和 `profile/compatibility.profile.json`；上游 SDK/ABI 变化导致编译失败时修复兼容性，不要直接删除插件。 |
| `include/cabbird/plugin_support/world_hud.hpp` | 同时保留上游 `hasFilters` 机制（`DrawControls`、`Select`、`PublishChoices`、`NamedCaption`、`ResetGuide`、`ExtendSchema`、`PrepareLabels`、`LoadSettings`、`SaveSettings`）和 fork 的 `Step`、`DrawSettings`、`initialHeight` 钩子，以及宝箱字段/绘制与蛋/宝箱计数；`DrawSettings` 在两个分支之后统一调用。合并后确认 EggHud、CaptureBook、EggChestHud 三个插件都能编译。 |
| `include/cabbird/launcher/release_update.hpp` | 保持 `kReleaseRepository=jamse42/flyfish` 和 `kReleasePageUrl` 指向 fork；如果上游新增更新逻辑，确保查找、页面地址和资产 URL 校验仍指向 fork。 |
| `docs/user-guide/built-in-plugins.md` | 保留 Appearance Tools 行/说明、SpecialDormOutfit 无拥有门槛描述和非外观旧插件限制；合并上游新增的文档段落。 |

解决冲突后执行：

```bash
git diff --check
pwsh -NoProfile -File tools/check_plugin_i18n.ps1
pwsh -NoProfile -File tools/check_plugin_profiles.ps1
git add <明确解决冲突的文件>
git commit -m "chore: merge upstream main"
```

如需只检查外观插件，可将脚本参数缩小为：

```bash
pwsh -NoProfile -File tools/check_plugin_i18n.ps1 -Plugin AppearanceTools,DormOutfit,SpecialDormOutfit
pwsh -NoProfile -File tools/check_plugin_profiles.ps1 -Plugin AppearanceTools,DormOutfit,SpecialDormOutfit
```

推送 main 后观察 GitHub Actions：

```bash
git push origin main
gh run list -R jamse42/flyfish --limit 5
gh run view <run-id> -R jamse42/flyfish --json status,conclusion,jobs
```

本机没有 MSVC 编译环境时，以 GitHub Actions 构建结果为准。push main 会运行构建并上传 runtime/tools artifacts，不会创建 GitHub Release。

## 正式发布流程

当前最新发布版本是 `v1.8.0`，提交 `2f29974`。fork 发布版本号与上游最新 tag 保持同步（当前上游最新 tag 为 `v1.8.0`），且应大于 fork 当前最新版本，使用 `v<major>.<minor>.<patch>` 标签；工作流通过标签名设置 `CABBIRD_RELEASE_VERSION`，不需要手改版本头或生成文件。

```bash
git status --short --branch
git add <本次需要的明确文件>
git diff --cached --check
git commit -m "<type>(scope): <subject>"
git tag v1.8.0
git push origin main refs/tags/v1.8.0
```

说明：

- `main` 和 tag 一起推送时通常会触发两个 workflow：main 的普通构建，以及 tag 的构建 + 正式发布。以 tag 对应的运行结果为准。
- `.github/workflows/windows.yml` 的 tag 流程会：
  - 以 `CABBIRD_RELEASE_VERSION=$GITHUB_REF_NAME` 配置并构建；
  - 运行 `tools/package_release.ps1` 生成 runtime / sdk / tools / symbols 归档；
  - `release` job 用 `git-cliff` 生成更新日志、上传 GitHub Release 资产并执行 attestation；
  - 将 symbols 上传为 Actions artifact `cabbird-symbols-windows-x64`，不放进 GitHub Release 资产列表；
  - Discord 公告在未配置 `DISCORD_WEBHOOK_URL` secret 时自动跳过。
- `tools/package_release.ps1` 要求工作区干净，并且 CMake 配置版本必须等于 tag 版本；不要在发布前手改生成的版本文件。

发布后核对：

```bash
gh run view <tag-run-id> -R jamse42/flyfish --json status,conclusion,jobs
gh release view v1.8.0 -R jamse42/flyfish --json tagName,publishedAt,isDraft,isPrerelease,assets
gh api repos/jamse42/flyfish/releases/latest --jq '{tag_name,published_at,assets:[.assets[]|{name,size,digest,browser_download_url}]}'
```

建议把 runtime 包下载到 `.temp/release-v<version>/` 检查：

1. runtime ZIP 中存在 `Cabbird/plugins/AppearanceTools/plugin.dll`、`Cabbird/plugins/DormOutfit/plugin.dll`、`Cabbird/plugins/SpecialAppearanceandOpacity/plugin.dll`；
2. 三个插件的 manifest 版本与本次发布一致（当前基线分别为 `1.1.0`、`0.1.5`、`1.2.2`）；
3. `CabbirdLauncher.exe` 内包含 `jamse42/flyfish`，确认启动器更新检查已编入发布包；
4. `releases/latest` 返回的 runtime 资产名、下载 URL 和 SHA-256 digest 符合启动器更新逻辑要求。

补充：本 fork 的第一个 tag `v1.6.2` 发布时还没有历史 tag 可供对比，因此 git-cliff 列出了完整历史；`v1.7.0` 以 `v1.6.2` 为基准、`v1.8.0` 以 `v1.7.0` 为基准生成增量更新日志。

## 维护检查清单

- 开始前阅读 `AGENTS.md` 和本文档，执行 `git status --short --branch`，保留无关改动。
- 只做需求范围内最小改动，不顺手恢复根目录 `README.md`，不修改上游归属地址（除非明确决定）。
- 修改外观插件：同步检查 `CabbirdBuiltinPlugins.cmake`、`RemoveRetiredPluginPackages.cmake`、`plugin_load_policy.cpp`、插件文档、locales、版本号（manifest / descriptor / NOTICE / README）。
- 修改启动器更新检查：同步检查 `release_update.hpp`、发布资产命名和 `releases/latest` 返回结构。
- 修改行为后运行 `git diff --check`、i18n 检查、Profile 检查；无本地编译环境则推送触发 GitHub Actions。
- fork 专属行为变化必须同步更新本文档；提交使用 Conventional Commits，只暂存明确文件。
- 发布前确认版本号大于当前最新 tag；发布后核对 Actions、Release、资产 digest、runtime 包内容和启动器内仓库字符串。
