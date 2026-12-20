# Animation — 骨骼动画缩小版

对照 HazelEngine AnimationGraph 的缩小实现：按 `AnimationComponent` 采样片段，写骨骼实体或蒙皮矩阵。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-18-animation.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `Skeleton.*` | 骨骼层级 |
| `AnimationClip.*` | 关键帧采样、`AnimationPose` |
| `AnimationSystem.*` | 每帧 Update、蒙皮矩阵 |

相关资产在 `Asset/`：`SkeletonAsset`、`AnimationAsset`、`AnimationControllerAsset`。导入走 `AssimpAnimationImporter`。

场景组件：`AnimationComponent`、`SkinnedMeshComponent`。

---

## 流程

```
OnUpdateRuntime
  → AnimationSystem::Update
       采样当前 StateIndex / AnimationTime
       有 BoneEntities → 写子实体 Transform
       否则记下 RuntimePose
  → SceneRenderer 提交 SkinnedMesh 时 ComputeSkinnedBoneMatrices
```

脚本：`entity.GetAnimation()` 可改 StateIndex、AnimationTime、IsAnimationPlaying。LD51 玩家移动时播动画。

---

## 修改时注意

- `RuntimePose` / `HasRuntimePose` 不序列化。
- 单测：`tests/AnimationTests.cpp`。
