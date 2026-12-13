# OpenGL-Fireworks 组员协作指南

**在自己的 `feature/...` 分支写代码，向 `develop` 提交合并请求（PR）。** 组长在联调通过后把 `develop` 合入 `main`。刚克隆时默认进入 `main`，请先切换分支再编译。

## 1. 找到自己的分支

| 成员 | 已创建的分支 | 主要负责范围 |
| --- | --- | --- |
| 一 | `feature/01-framework` | `code/core/`、主程序、公共类型、构建配置与联调 |
| 二 | `feature/02-particle` | `code/particle/`、粒子物理、事件、批量绘制 |
| 三 | `feature/03-effects` | `code/effects/`、`code/assets/shows/`、形状与表演编排 |
| 四 | `feature/04-scene` | `code/scene/`、天空、地面、灯光、水面材质及纹理 |
| 五 | `feature/05-rendering` | `code/rendering/`、HDR、Bloom、反射纹理生成 |
| 六 | `feature/06-interaction` | `code/interaction/`、`code/assets/audio/`、面板、音效与表演播放 |

测试放在 `code/test/模块名/`，着色器放在 `code/shaders/模块名/`。修改公共接口、构建配置、第三方库或其他模块前先和负责人沟通。参阅[开发版接口说明](https://github.com/Yu-Lin1/OpenGL-Fireworks/blob/develop/docs/API.md)。

## 2. 第一次下载与运行

先接受 GitHub 的协作者邀请。安装 Git、CMake 3.18+、Ninja 和 MSYS2 MinGW64 的 GCC/G++，确认 PowerShell 能找到这些命令。

以下示例以**成员二**为例，其他成员把分支名和模块目录换成表中自己的。已有本地仓库的同学直接进入仓库，跳过克隆。

```powershell
git clone https://github.com/Yu-Lin1/OpenGL-Fireworks.git
cd OpenGL-Fireworks
git fetch origin
git switch feature/02-particle
git status -sb
git config user.name
git config user.email
```

第一行应显示自己的分支。检查姓名与邮箱，GitHub 根据提交邮箱关联作者。若有误，用下面两条命令设置当前仓库，先替换引号中的文字。隐私邮箱可从 [GitHub 邮箱设置](https://github.com/settings/emails) 复制。

```powershell
git config --local user.name "你的用户名"
git config --local user.email "你的已验证邮箱或 GitHub 隐私邮箱"
```

## 3. 每天开始前同步公共工程

先运行 `git status`。若有未提交的修改，先保存并提交，确认工作区干净再继续。在**自己的分支**运行：

```powershell
git fetch origin
git pull --ff-only
git merge origin/develop
.\build.ps1 -Run
```

每一步成功再执行下一步。脚本会编译、测试并打开预览，按 Esc 退出。只测试用 `.\build.ps1`。没有图形桌面时可运行 `.\build.ps1 -Headless`，它会跳过 OpenGL 绘制测试，提交时请说明。

## 4. 提交自己的工作

只添加实际修改的目录。下面以粒子模块和测试为例：

```powershell
.\build.ps1
git status -sb
git add -- code/particle/ code/test/particle/
git diff --cached --stat
git diff --cached --check
git commit -m "feat: 实现粒子重力与寿命回收"
git push
```

检查有没有漏掉着色器和资源。不要提交个人绝对路径、密钥、构建目录或临时文件。误暂存时可用 `git restore --staged -- 文件路径`，本地修改仍会保留。

## 5. 向组长申请合并

1. 打开 [New pull request](https://github.com/Yu-Lin1/OpenGL-Fireworks/compare/develop...feature/02-particle)，示例预选成员二。确认 **base 为 develop，compare 为自己的 feature 分支**。
2. 检查 Files changed，确认只包含预期改动。若没有差异，检查是否已 commit 和 push。
3. 点击 Create pull request，填写功能、测试和依赖信息。有画面变化时附截图。通知组长审核。
4. 需要修改时，在同一分支继续提交并推送，已有 PR 会自动更新。合并后保留长期使用的成员分支，下次开发前按第 3 节同步。

可复制以下内容填写 PR：

```text
完成功能及对应成员：
运行命令、测试结果及复现步骤：
是否修改公共接口、依赖或资源路径：
截图、已知问题及联调需求：
```

## 6. 组长审核与发布

- 检查目标分支、修改范围和测试结果。建议用 **Create a merge commit** 保留长期分支的合并关系。合并后在最新 develop 运行完整测试，并通知组员同步。
- 最终验收时从 [develop 向 main 发起 PR](https://github.com/Yu-Lin1/OpenGL-Fireworks/compare/main...develop)，核对程序、资源和交付材料。
- main 和 develop 通过 PR 更新，禁止强推和删除。团队约定由组长审核合并。仓库规则未强制指定审核人，组员请勿自行合并。

## 7. 遇到问题先保留工作

| 现象 | 操作 |
| --- | --- |
| 403 或没有推送权限 | 检查协作者邀请和登录账号，使用 `git remote -v` 核对仓库地址。 |
| 推送提示受保护 | 运行 `git branch --show-current`。若误在 main 或 develop 编写代码，先用 `git switch -c rescue/my-work` 保存到新分支，联系组长转移修改。 |
| 合并冲突 | 用 `git status` 查冲突文件，与负责人确认后编辑、移除冲突标记、暂存并执行 `git merge --continue`。不确定时在合并过程中用 `git merge --abort` 返回。 |
| 提示历史无关或无法快进 | 停止推送，保留原目录和修改。仓库曾修正早期提交作者，旧副本可在另一个目录重新克隆，再迁移自己的改动。不要强推。 |
