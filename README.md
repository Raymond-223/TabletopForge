<div align="center">

<h1>桌面场景生成 · TabletopForge</h1>

<p><b>照片引导的桌面场景重建 · 程序化建模 · OpenGL 实时 PBR 渲染</b></p>

<p>
<a href="LICENSES/Dandelion_MPL-2.0.txt"><img src="https://img.shields.io/badge/License-MPL%202.0-2b7de9?style=flat-square" alt="License"></a>
<img src="https://img.shields.io/badge/Platform-Windows%20x64-0078d4?style=flat-square" alt="Platform">
<img src="https://img.shields.io/badge/OpenGL-3.3%20Core-5586a4?style=flat-square" alt="OpenGL">
<img src="https://img.shields.io/badge/Language-C%2B%2B20-00599c?style=flat-square" alt="C++20">
<a href="https://github.com/XJTU-Graphics/dandelion"><img src="https://img.shields.io/badge/Framework-Dandelion-7e57c2?style=flat-square" alt="Framework"></a>
</p>

<p><img src="https://img.shields.io/badge/%E8%AE%A1%E7%AE%97%E6%9C%BA%E5%9B%BE%E5%BD%A2%E5%AD%A6-%E8%AF%BE%E7%A8%8B%E9%A2%98%E7%9B%AE%E4%B8%80-8e44ad?style=flat-square" alt="Course"></p>

<a href="previews/overview.png"><img src="previews/overview.png" width="700" alt="场景总览"></a>

<p><sub>场景总览 — 圆桌、靠垫、游戏手柄、纸巾包、矿泉水瓶与接影地面（实时视口导出）</sub></p>

</div>

---

## 📸 效果对照

七张真实照片分别在估计机位下重渲染，左侧为原照片，右侧为实时渲染结果；RMS 为对应特征点的重投影误差。

<table align="center">
  <tr>
    <td align="center" width="50%">
      <a href="previews/photo_0_comparison.jpg"><img src="previews/photo_0_comparison.jpg" alt="视角 01 对照"></a><br>
      <sub><b>视角 01</b> · 高角度俯拍 · RMS 8.7 px</sub>
    </td>
    <td align="center" width="50%">
      <a href="previews/photo_1_comparison.jpg"><img src="previews/photo_1_comparison.jpg" alt="视角 02 对照"></a><br>
      <sub><b>视角 02</b> · 斜上方俯视 · RMS 5.9 px</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="previews/photo_3_comparison.jpg"><img src="previews/photo_3_comparison.jpg" alt="视角 03 对照"></a><br>
      <sub><b>视角 03</b> · 高角度斜俯视 · RMS 8.4 px</sub>
    </td>
    <td align="center" width="50%">
      <a href="previews/photo_4_comparison.jpg"><img src="previews/photo_4_comparison.jpg" alt="视角 04 对照"></a><br>
      <sub><b>视角 04</b> · 低角度侧视 · RMS 11.2 px</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="previews/photo_6_comparison.jpg"><img src="previews/photo_6_comparison.jpg" alt="视角 05 对照"></a><br>
      <sub><b>视角 05</b> · 垂直俯拍 · RMS 13.9 px</sub>
    </td>
    <td align="center" width="50%">
      <a href="previews/photo_2_comparison.jpg"><img src="previews/photo_2_comparison.jpg" alt="视角 06 对照"></a><br>
      <sub><b>视角 06</b> · 低角度仰视 · RMS 22.1 px</sub>
    </td>
  </tr>
  <tr>
    <td colspan="2" align="center">
      <a href="previews/photo_5_comparison.jpg"><img src="previews/photo_5_comparison.jpg" width="430" alt="视角 07 对照"></a><br>
      <sub><b>视角 07</b> · 仰视桌底（Underside 机位）· RMS 18.4 px</sub>
    </td>
  </tr>
</table>

> 误差主要来自照片无标尺导致的尺度与内参估计偏差，以及低角度视角下被遮挡的物体厚度。

## ✨ 功能特性

| 能力 | 实现要点 |
|---|---|
| **程序化几何** | 圆桌、靠垫、游戏手柄、纸巾包、矿泉水瓶全部由参数化轮廓生成，未使用扫描或生成式资产；`tools/generate_scene.py` 可一键重建 |
| **照片引导标定** | 以桌面直径 0.8 m、高 0.72 m 为比例基准，逐张照片估计机位与内参，七机位 RMS 5.9–22.1 px |
| **PBR 材质** | GGX 高光 + 金属度/粗糙度；albedo、normal、rough 贴图取自照片，经裁剪、透视矫正与亮度归一化，法线/粗糙度由亮度高频近似 |
| **点光源阴影** | 最多 4 盏可编辑点光源，各带 6 面立方体阴影贴图，分辨率随画质档位 384 / 512 / 1024 |
| **平面反射** | 桌面单独渲染镜像视角得到反射图，按粗糙度衰减，用于桌面上的倒影 |
| **局部环境反射** | 按物体采样以自身为中心的立方体环境图（64 / 128 / 256），近似局部 IBL |
| **透明与吸收** | 水瓶采用双遍渲染 + 厚度/背面深度贴图 + Beer–Lambert 吸收，区分瓶身 PET 与水层 |
| **后处理** | HDR 帧缓冲 + 色调映射；环境遮蔽与环境反射均可开关调试 |
| **交互编辑** | 点击拾取整个物体、拖拽平移、右侧面板调整变换与灯光、场景 JSON 保存/加载、F12 导出视口 |
| **动态画质** | 相机或物体交互时自动降低阴影/环境采样，静止 10 帧后恢复静态画质 |

## 🚀 快速开始

**运行**：Windows x64、OpenGL 3.3 及以上；解压后保留目录结构，双击 `运行场景.cmd`。

**操作**：

| 操作 | 说明 |
|---|---|
| `Alt` + 左键 / 中键拖动 | 环绕观察 |
| `Ctrl` + 拖动 | 平移视图 |
| 滚轮 | 缩放 |
| 左键点击物体 | 选中整个物体 |
| `Shift` + 拖动 | 移动选中物体（`Ctrl+Shift` 保持高度） |
| 右侧面板 · Assets | 平移、旋转、缩放数值编辑 |
| 右侧面板 · Lights | 位置、颜色、强度、半径与投影开关 |
| 右侧面板 · Camera | 切换预设机位（含 Underside 桌底机位） |
| Photo comparison | 查看原照片及对应机位 |
| `F1` / `F12` | 隐藏界面 / 导出当前视口 |

**编译**：安装 VS 2022 C++ 桌面开发组件、Windows SDK、CMake 3.24+，双击 `编译项目.cmd`，Release 程序会自动复制到项目根目录。

## 📁 目录结构

```text
.
├── 运行场景.cmd / dandelion.exe        # 启动入口与可执行程序
├── 编译项目.cmd / source/              # 完整源码与编译入口（CMake + VS2022）
├── scene/                              # 程序化生成的几何与材质
│   ├── *.obj, materials.mtl
│   └── textures/                       # albedo / normal / rough 贴图
├── resources/                          # 着色器、图标与字体
├── photos/                             # 七张参考照片
├── previews/                           # 场景总览与七张对照图
├── tools/                              # 几何生成与材质预处理脚本
├── layout.json / photo_cameras.json    # 估计尺寸、摆放与照片机位
├── asset_manifest.json 等              # 资产与材质来源说明
└── LICENSES/                           # 第三方许可与署名
```

## 🔧 技术路线

1. **尺度与摆放**
   照片没有标尺，以桌面直径 0.8 m、高 0.72 m 建立世界尺度。靠垫约 0.43 × 0.105 × 0.41 m、手柄约 0.16 × 0.05 × 0.12 m、纸巾包约 0.136 × 0.05 × 0.096 m、水瓶约 0.058 × 0.17 × 0.058 m，全部记录在 `layout.json`。

2. **程序化几何**
   `tools/generate_scene.py` 按参数化轮廓生成各物体网格（含靠垫夹层、手柄按键、瓶身加强筋等细节），输出 `scene/*.obj`；`tools/detail_geometry.py` 负责细节几何，`tools/meshlib.py` 为网格工具库。

3. **纹理与材质**
   布料、包装、瓶标等纹理来自用户照片裁剪、透视矫正与亮度归一化；法线和粗糙度由亮度高频近似；木纹由程序生成。`tools/prepare_materials.py` 可重跑预处理（依赖见 `tools/requirements.txt`）。每个资产的来源与处理记录在 `asset_manifest.json`、`texture_manifest.json`、`material_preparation.json`。

4. **机位估计**
   为每张照片估计相机位姿与内参并写入 `photo_cameras.json`；在程序中点击 Photo comparison 即可用同一机位渲染并与原照片并排对照。

5. **渲染管线**
   阴影图 → 桌面平面反射 / 物体环境图 → PBR 主通道（GGX + 吸收近似）→ HDR 色调映射 → 视口输出。

6. **交互与性能**
   拾取基于屏幕射线与 AABB；连续操作时自动降低采样，静止 10 帧后恢复；性能采样每项 150 帧，剔除前 20 帧预热与最后截图导出帧。

## ⚡ 性能

| 场景 | 平均帧率（Intel Arc · 1100×700） |
|---|---:|
| 连续相机操作 | **69.8 FPS** |
| 移动物体 | 18.4 FPS |
| 调整灯光 | 22.1 FPS |

后两项尚未达到 30 FPS 目标，交互时会降低阴影与反射采样质量，主视图保持窗口分辨率。

## ⚠️ 已知不足

- 手柄轮廓、低角度下的靠垫厚度、纸巾包装细节与原照片照明仍有差距；
- 局部环境反射与水瓶透明为近似实现，非严格体积散射；
- 桌底预设机位位于立柱之外，自由相机仍允许进入几何内部；
- 照片无标尺，尺寸与相机内参均为估计值。

## 📄 许可与致谢

- 框架来自 [XJTU-Graphics/dandelion](https://github.com/XJTU-Graphics/dandelion)，使用 MPL-2.0 许可；
- 题目还参考了 TabletopGen、ShapeR 公开项目，但**未使用**其权重或生成资产；
- 第三方依赖（glfw、glad、imgui、assimp、spdlog、stb）的许可见 `LICENSES/` 与 `source/deps/`；
- 新增建模与渲染代码由 AI 辅助开发；
- 几何、材质与照片均由课程作业作者提供。
