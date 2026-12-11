# 俄罗斯方块（C++ / raylib）

一个从零手写的俄罗斯方块，包含两个版本：

- **图形版（推荐）**：raylib + 中文 UI，完整玩法
- **控制台版**：最早练手用的字符界面版本，保留作对照

![游戏截图](screenshot.png)

## 目录结构

```
game/
├── README.md                  ← 本说明
├── screenshot.png             ← 图形版截图
├── shared/                    ← 两个版本共用的游戏逻辑
│   ├── tetris.h
│   └── tetris.cpp
├── Tetris/                    ← 控制台版
│   └── Tetris/
│       ├── Tetris.slnx
│       └── Tetris/
│           ├── Tetris.vcxproj
│           └── main.cpp
└── TetrisGfx/                 ← 图形版（raylib）
    ├── TetrisGfx.slnx
    ├── TetrisGfx/
    │   ├── TetrisGfx.vcxproj
    │   ├── main.cpp
    │   └── libs/raylib/       ← raylib 6.2 预编译静态库
    └── dist/                  ← 可分发版本
        ├── TetrisGfx-win64/
        └── TetrisGfx-v1.0-win64.zip
```

## 快速开始

- **图形版**：用 Visual Studio 打开 `TetrisGfx/TetrisGfx.slnx`，平台选 **x64**，按 Ctrl+F5
- **控制台版**：打开 `Tetris/Tetris/Tetris.slnx`，按 Ctrl+F5
- **直接玩**：打开 `TetrisGfx/dist/TetrisGfx-win64/`，双击 `TetrisGfx.exe`

## 操作

| 按键 | 功能 |
|------|------|
| A / D | 左右移动（长按连发） |
| S | 软降（长按连发） |
| W | 旋转（带简化墙踢） |
| C | 暂存 / 交换 |
| 空格 | 硬降 |
| P | 暂停 / 继续 |
| R | 游戏结束后重新开始 |
| Q / Esc | 退出 |

## 功能

- 7 种方块、7-bag 随机、下一块预览、Hold 暂存、落点影子（Ghost）
- 消行计分（100/300/500/800 × 等级）、每 10 行升级加速
- Lock Delay、暂停、游戏结束与重开
- 控制台彩色字符版 + raylib 彩色图形版
- 程序化生成音效（无需音频文件）、中文 UI
  （依赖系统黑体，缺失时自动切换英文）

## 共享逻辑说明

`shared/tetris.cpp` / `tetris.h` 同时被两个项目引用：

- 控制台版通过 `..\..\..\shared\` 引用
- 图形版通过 `..\..\shared\` 引用

游戏规则只维护一份，两个版本行为一致；渲染和输入各自实现。

## 构建环境

- Visual Studio 2026（C++ 桌面开发工作负载）
- C++20，MSVC v145
- 图形版已内置 raylib 6.2 预编译库，无需额外安装
- 项目统一使用 `/utf-8` 与 `/MD` 运行时（与 raylib 预编译库匹配）

## 清理缓存

构建缓存 `.vs/` 和 `x64/` 文件夹可以随时删除（先关闭 Visual Studio），
下次打开或构建时会自动重新生成。`dist/` 发布包不受影响。
