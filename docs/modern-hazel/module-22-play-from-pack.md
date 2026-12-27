# M22 — Runtime 硬化（Editor Play 回到 CopyTo）

> 承接 M21 Pack/SoundBank 闭环。Hazel-Runtime 从 `AssetPack.hap` 启动；编辑器 Play 与完整版 HazelEngine 一样用 `CopyTo`，复用已加载的 Editor 资产。

---

## 目标

| 项 | 说明 |
|----|------|
| Editor Play | `m_EditorScene->CopyTo(m_RuntimeScene)`，不打 Pack、不切 Runtime |
| Stop 恢复 | `OnRuntimeStop` 后丢弃 runtime 场景，重载脚本 |
| Runtime 校验 | Pack 含 `SoundConfig` 时，`SoundBank.hsb` 缺失或加载失败 → 启动失败 |
| Launcher 部署 | POST_BUILD 复制 `Sample.js` 到 bundled SampleProject（与 Runtime 一致） |

---

## Editor Play 流程

```
Alt+P (Play)
  1. CopyTo 复制编辑场景
  2. OnRuntimeStart()
  3. 资产继续走 EditorAssetManager 缓存

Alt+P (Stop)
  1. OnRuntimeStop
  2. 丢弃 runtime 场景
  3. ReloadScriptEngine
```

AssetPack 只由 **Build → Build Asset Pack** 或 CLI 生成，给 Hazel-Runtime 使用。

---

## AssetPack::RequiresSoundBank

扫描 Pack 索引中所有场景的 `AssetInfo.Type == SoundConfig`。SampleProject Main 场景引用 `SC_Click`，因此 Runtime 要求 `SoundBank.hsb` 存在。编辑器 Play 通过 Editor 资产直接读 SoundConfig / wav。

---

## 与 M19「刻意未做」的关系

| M19 项 | 当前状态 |
|--------|----------|
| Play 从 Pack 加载 | 编辑器 Play 回到 `CopyTo`；Pack 只给 Runtime |
| Pack 内嵌 Sample.js | 仍从磁盘 `Scripts/Binaries/` |
| Tiering / ShaderPack | 未做 |

---

## 验证

```powershell
cmake --build --preset=debug --target Hazelnut Hazel-Runtime HazelTests
cd build\msvc-debug; ctest -C Debug --output-on-failure
```

- Hazelnut 打开 SampleProject → Play：应能跑场景，Stop 后回到编辑态
- Hazel-Runtime 仍从 Pack 启动；删除 `SoundBank.hsb` 后 Runtime 应报错退出

---

## 相关模块

- M19 Runtime — [module-19-runtime-launcher.md](./module-19-runtime-launcher.md)
- M21 Pack 闭环 — [module-21-runtime-pack-closure.md](./module-21-runtime-pack-closure.md)
