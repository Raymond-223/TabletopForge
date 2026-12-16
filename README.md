<div align="center">

<h1>桌面场景生成 · TabletopForge</h1>

<p><b>基于七张真实照片的程序化建模与实时渲染</b></p>

<p>
<a href="LICENSES/Dandelion_MPL-2.0.txt"><img src="https://img.shields.io/badge/License-MPL%202.0-2b7de9?style=flat-square" alt="License"></a>
<img src="https://img.shields.io/badge/Platform-Windows%20x64-0078d4?style=flat-square" alt="Platform">
<img src="https://img.shields.io/badge/OpenGL-3.3%20Core-5586a4?style=flat-square" alt="OpenGL">
<img src="https://img.shields.io/badge/Language-C%2B%2B20-00599c?style=flat-square" alt="C++20">
<img src="https://img.shields.io/badge/Triangles-150%2C798-16a085?style=flat-square" alt="Triangles">
<a href="https://github.com/XJTU-Graphics/dandelion"><img src="https://img.shields.io/badge/Framework-Dandelion-7e57c2?style=flat-square" alt="Framework"></a>
</p>

<a href="assets/hero-scene.jpg"><img src="assets/hero-scene.jpg" width="760" alt="场景总览"></a>

<p><sub>实时视口导出：圆桌、靠垫、游戏手柄、纸巾包、矿泉水瓶与接影地面</sub></p>

</div>

<table align="center">
  <tr>
    <td align="center" width="25%"><h2>7</h2><sub>组照片机位</sub></td>
    <td align="center" width="25%"><h2>150,798</h2><sub>三角形</sub></td>
    <td align="center" width="25%"><h2>4</h2><sub>路动态光源</sub></td>
    <td align="center" width="25%"><h2>69.8</h2><sub>FPS · 相机环绕</sub></td>
  </tr>
</table>

> 课程：计算机图形学 · 课程作业一　|　小组：李欣泽（计试2401）、孙柯（计算机2404）、孙文立（计算机2401）

---

## ✨ 实时渲染效果

同一共享场景在不同布光条件下的真实程序输出，全部为 1100×700 实时视口导出：

<table align="center">
  <tr>
    <td align="center" width="50%"><a href="assets/lights-1.jpg"><img src="assets/lights-1.jpg" alt="左侧单灯"></a><br><sub>世界左侧单灯</sub></td>
    <td align="center" width="50%"><a href="assets/lights-2.jpg"><img src="assets/lights-2.jpg" alt="右侧单灯"></a><br><sub>世界右侧单灯</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><a href="assets/lights-3.jpg"><img src="assets/lights-3.jpg" alt="后方单灯"></a><br><sub>后方单灯</sub></td>
    <td align="center" width="50%"><a href="assets/lights-4.jpg"><img src="assets/lights-4.jpg" alt="桌下光源"></a><br><sub>桌面下方光源</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><a href="assets/lights-5.jpg"><img src="assets/lights-5.jpg" alt="暖冷组合"></a><br><sub>暖色与冷色组合</sub></td>
    <td align="center" width="50%"><a href="assets/lights-6.jpg"><img src="assets/lights-6.jpg" alt="红蓝双色"></a><br><sub>红蓝双色独立光源</sub></td>
  </tr>
</table>

单灯图用于观察方向、遮挡与桌下照明；组合图定性检查光源颜色独立控制与叠加。

## 📸 七组照片对照

同一共享场景、同一机位重新渲染，左侧为原照片，右侧为实时渲染结果：

<table align="center">
  <tr>
    <td align="center" width="50%"><a href="previews/photo_0_comparison.jpg"><img src="previews/photo_0_comparison.jpg" alt="VIEW 01"></a><br><sub><b>VIEW 01</b> · RMS 8.69 px</sub></td>
    <td align="center" width="50%"><a href="previews/photo_1_comparison.jpg"><img src="previews/photo_1_comparison.jpg" alt="VIEW 02"></a><br><sub><b>VIEW 02</b> · RMS 5.90 px</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><a href="previews/photo_2_comparison.jpg"><img src="previews/photo_2_comparison.jpg" alt="VIEW 03"></a><br><sub><b>VIEW 03</b> · RMS 22.06 px</sub></td>
    <td align="center" width="50%"><a href="previews/photo_3_comparison.jpg"><img src="previews/photo_3_comparison.jpg" alt="VIEW 04"></a><br><sub><b>VIEW 04</b> · RMS 8.45 px</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><a href="previews/photo_4_comparison.jpg"><img src="previews/photo_4_comparison.jpg" alt="VIEW 05"></a><br><sub><b>VIEW 05</b> · RMS 11.20 px</sub></td>
    <td align="center" width="50%"><a href="previews/photo_5_comparison.jpg"><img src="previews/photo_5_comparison.jpg" alt="VIEW 06"></a><br><sub><b>VIEW 06</b> · 仰视桌底 · RMS 18.38 px</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><a href="previews/photo_6_comparison.jpg"><img src="previews/photo_6_comparison.jpg" width="360" alt="VIEW 07"></a><br><sub><b>VIEW 07</b> · 近垂直俯拍 · RMS 13.89 px</sub></td>
  </tr>
</table>

地标 RMS 仅衡量人工标注点的重投影误差（7 组均值 12.65 px），不代表整图相似度；原照片背景不属于桌面重建范围。

## 🧭 从照片到实时场景

```mermaid
flowchart LR
    P["七张实拍照片<br/>地标与轮廓标注"] --> C["相机内外参拟合<br/>photo_cameras.json"]
    P --> G["程序化几何<br/>旋转体 · 高度场 · 放样"]
    P --> T["材质贴图<br/>透视矫正 · 亮度归一化"]
    G --> L["共享布局<br/>layout.json"]
    C --> L
    L --> R["Dandelion 实时渲染"]
    T --> R
    R --> I["交互编辑 · 验证"]
```

| 模块 | 关键位置 | 职责 |
|---|---|---|
| 资产生成 | `tools/generate_scene.py` `detail_geometry.py` | 参数网格、分件、UV 与元数据 |
| 照片与布局 | `layout.json` `photo_cameras.json` | 共享摆放与七组估计机位 |
| 场景结构 | `source/src/scene` | Group、子网格、相机与材质 |
| 交互控制 | `source/src/ui` | 选择、完整资产变换、参数编辑 |
| 实时渲染 | `source/src/render/preview_renderer.cpp` | 阴影、探针、平面反射、主视图 |
| 材质着色 | `resources/shaders/tabletop.frag` | GGX、AO、透射与调试视图 |
| 验证 | `tools/`、报告实验记录 | 参考求交、解析对照与真实截图 |

统一世界变换 `Mworld = Mgroup · Mlocal`：渲染、阴影、反射与拾取以更新后的世界变换为共同输入；非均匀缩放下法线使用线性部分的逆转置。

## 🔍 程序化建模

六组资产全部由参数化方法生成，未使用扫描或生成式资产，合计 **150,798** 个三角形：

| 资产 | 三角形 | 尺寸 / m | 建模方法 |
|---|---:|---|---|
| 桌子 | 7,372 | 直径 0.80 / 高 0.72 | 旋转体（桌面 8 点 / 底盘 13 点 / 立柱 5 点轮廓）+ 安装板与紧固件 |
| 靠垫 | 60,084 | 0.43 × 0.105 × 0.41 | 参数高度场上下曲面 + 448 点连续包边 + 拉链、标签 |
| 手柄 | 17,164 | 约 0.16 × 0.05 × 0.12 | 照片轮廓 → Chaikin → 拉普拉斯平滑 → 傅里叶放样 |
| 纸巾包 | 25,632 | 约 0.136 × 0.05 × 0.096 | 高次幂曲面 + 高斯凹陷 + 热封锯齿 |
| 水瓶 | 40,544 | 约 0.058 × 0.17 × 0.058 | 旋转体瓶壳（五瓣底、双圈螺纹）+ 标签 + 防拆环 + 水体 |
| 地面 | 2 | 16 × 16 | 接影辅助平面 |

<table align="center">
  <tr>
    <td align="center" width="33%"><img src="assets/geo-table-wire.png" alt="圆桌线框"><br><sub>线框 · 圆桌</sub></td>
    <td align="center" width="33%"><img src="assets/geo-cushion-wire.png" alt="靠垫线框"><br><sub>线框 · 靠垫</sub></td>
    <td align="center" width="33%"><img src="assets/geo-controller-wire.png" alt="手柄线框"><br><sub>线框 · 手柄</sub></td>
  </tr>
  <tr>
    <td align="center" width="33%"><img src="assets/geo-cushion.png" alt="靠垫灰模"><br><sub>灰模 · 靠垫</sub></td>
    <td align="center" width="33%"><img src="assets/geo-controller.png" alt="手柄灰模"><br><sub>灰模 · 手柄</sub></td>
    <td align="center" width="33%"><img src="assets/geo-tissue.png" alt="纸巾包灰模"><br><sub>灰模 · 纸巾包</sub></td>
  </tr>
  <tr>
    <td colspan="3" align="center"><img src="assets/geo-bottle-parts.png" width="220" alt="水瓶分件"><br><sub>分件 · 水瓶（瓶壳、标签、防拆环、螺纹、水体）</sub></td>
  </tr>
</table>

几个关键的几何细节：

- **旋转体**：二维径向轮廓沿环向展开，相邻环每段两个三角形；半径为零的端环产生退化面，按叉积平方阈值 `1e-22` 剔除。
- **靠垫高度场**：`g(q) = [√(q+0.06)−√0.06] / [√1.06−√0.06]`，`q = max(0,(1−u²)(1−v²))`；叠加 4 条纵向 + 2 条横向高斯折痕，边角做 `(1−0.028|v|¹²)` 收缩。
- **手柄轮廓**：100 点经 3 次 Chaikin（`Q=¾P+¼P_next`）得 800 点，再 12 次拉普拉斯平滑、256 点等弧长重采样，最后按

  $$p(t)=a_0+2\sum_{k=1}^{12} w_k\,[a_k\cos kt + b_k\sin kt]$$

  做低通放样，`k≤6` 权重 1，`k=7…12` 用 Hann 窗衰减至零。
- **纸巾包**：`y = 0.047 − 0.009(|u|¹⁰+|v|¹⁰) − G₁ + G₂`，高次幂把形变集中在边缘，热封锯齿由逐点交替的余弦扰动单独生成。

## 🎨 照片引导的材质

| 基色 | 法线 | 粗糙度 |
|:--:|:--:|:--:|
| <img src="assets/tex-cushion-albedo.jpg" width="180"> | <img src="assets/tex-cushion-normal.jpg" width="180"> | <img src="assets/tex-cushion-rough.jpg" width="180"> |
| <sub>贴图 · 靠垫基色</sub> | <sub>贴图 · 靠垫法线</sub> | <sub>贴图 · 靠垫粗糙度</sub> |

- **区域选取**：为每个材质在照片上标出四对点，用单应矩阵 `h(x) = ((Hx)₁/(Hx)₃, (Hx)₂/(Hx)₃)` 做透视矫正；手柄纹理用 7 个修补掩模遮掉摇杆、方向键与面键，减轻贴图与几何按钮的重复。
- **亮度归一化**：线性亮度 `lum = 0.2126L_R + 0.7152L_G + 0.0722L_B`，`gain = clamp(median(blur(lum)) / max(blur(lum),0.02), g_min, 1.5)`；纸巾与瓶标 `g_min = 0.65`，其余 0.45。
- **派生贴图**：`high = lum − GaussianBlur(lum, σ=3)`，法线由 Sobel 梯度 `n = normalize(−s·∂x high, +s·∂y high, 1)` 构造（布料 `s=0.55`，其余 `0.12`，手柄法线置平）；粗糙度 `clamp(0.5 + 0.4·high, 0.08, 0.98)`。
- **程序化木纹**：桌面木纹由着色器生成，不依赖照片。

![纸巾包装基色](assets/tex-tissue-albedo.jpg)

## 📷 相机标定

无标尺、无内参的七张照片，先做外参 + `log f` 的鲁棒拟合，再联合配准七组相机与四件资产的共享 XZ 位置（`refine_alignment.py`），最后按 VIEW 07 的按钮中心与包装四边形修整资产朝向（`refine_item_yaws.py`）、按桌底椭圆重估 VIEW 06（`refine_underside.py`）：

$$u = f_x\frac{X_c}{Z_c} + c_x,\qquad v = f_y\frac{Y_c}{Z_c} + c_y,\qquad f = \frac{H}{2\tan(\theta_y/2)}$$

| 机位 | 标注分辨率 | 垂直 FOV | 方向俯仰 | RMS / px | 对角线归一化 |
|---|---|---|---:|---:|---:|
| 01 | 900×675 | 55.36° | −58.23° | 8.69 | 0.773% |
| 02 | 900×675 | 41.78° | −39.62° | 5.90 | 0.525% |
| 03 | 900×675 | 18.92° | +2.87° | 22.06 | 1.961% |
| 04 | 525×700 | 51.55° | −47.67° | 8.45 | 0.965% |
| 05 | 900×675 | 73.44° | −8.12° | 11.20 | 0.995% |
| 06 | 525×700 | 77.25° | +17.50° | 18.38 | 2.100% |
| 07 | 525×700 | 54.51° | −66.66° | 13.89 | 1.587% |

> 桌面直径 0.8 m、桌高 0.72 m 是外部假定尺度约束；尺寸与相机内参均为估计值，不是实物测量。VIEW 03 误差最大，因为低机位下桌面轮廓扁平、地标少。

## 🖥 实时渲染管线

| 阶段 | 输入与输出 |
|---|---|
| 1 阴影更新 | 每光源 6 面径向深度 + 透明透射区间 |
| 2 环境探针 | 待更新时每帧最多一个探针，六方向采集 |
| 3 桌面平面反射 | 镜像相机渲染被裁剪后的辅助场景 |
| 4 主视图深度 | 不透明场景深度，供屏幕空间查询 |
| 5 主场景着色 | 直接光、反射、AO 与材质 |
| 6 背面 / 厚度 | 透明物体专用背面深度及法线 |
| 7 透明合成 | PET / 水体近似或通用透明路径 |
| 8 输出 | 线性 HDR → Reinhard → sRGB 编码 |

**立方体阴影与 PCSS 式软阴影**：点光源向六个方向写入径向深度，接收片元沿光源方向查询立方体阴影图；软阴影采用遮挡搜索、半影估计与多次可见性采样：

$$\theta_{penumbra} \approx R_{light}\,\frac{d_{receiver}-d_{blocker}}{d_{blocker}\,d_{receiver}}$$

透明物体额外保存进入 / 退出区间，参与 RGB Beer–Lambert 衰减；光源半径 0 / 0.025 / 0.1 m 时部分可见像素 0 / 2,867 / 12,351，验证了软阴影搜索随半径扩展。

**平面反射**：对桌面（`Woodgrain_table`）沿世界平面镜像相机位置、target 与 up：

$$p' = p - 2(n\cdot p + d)n$$

辅助 Pass 跳过反射面所属组并裁掉平面下方几何，只显示桌面上方物体的倒影。三方向解析对照误差 2.93 / 1.62 / 1.93 px。

**局部环境探针**：可见且 `surface==3` 或 `metallic>0.01` 的物体分配立方体探针，每帧最多重建一个；六方向测试各面读取 `RGB=(1,0,0)`，6/6 通过。

**透明与 GGX**：PET 薄壳 `thickness_scale=0.65 px`，水体取专用背面深度差，吸收系数 `σ=(1.80, 0.55, 0.25) m⁻¹`：

$$T(\ell)=\exp(-\sigma \ell),\qquad T(5\text{ mm}) = e^{-1.8\times0.005} \approx 99.10\%$$

通用透明材质另走屏幕空间折射路径（最多 80 次查询，累计步长 `0.001[e^{0.115i}−1]`）。GGX 中 `α = r²`，法线分布：

$$D(N,H)=\frac{\alpha^2}{\pi\left[(N\cdot H)^2(\alpha^2-1)+1\right]^2}$$

**AO 与色调映射**：12 方向黄金角半球采样（半径 0.035 m、深度偏置 0.0008 m、强度 0.6）；`c_mapped = c_HDR/(1+c_HDR)` 后按标准分段 sRGB 编码。

**三级缓存**：阴影 / 环境探针 / 平面反射各自维护签名；仅相机移动时阴影与探针通常复用，物体、灯光或材质变化时按签名更新，平面反射随主相机移动必然更新。

## ⚡ 性能与画质档

| 工况 | 平均 FPS | 平均帧时间 | P99 帧时间倒数 |
|---|---:|---:|---:|
| 相机环绕 | **69.8** | 14.3 ms | 15.4 FPS |
| 移动资产 | 18.4 | 54.4 ms | 9.0 FPS |
| 调节灯光 | 22.1 | 45.3 ms | 7.3 FPS |

测试条件：Intel Arc Graphics，1100×700，每工况 150 帧，剔除前 20 帧预热与最后导出帧。相机移动通常复用阴影与环境探针，资产 / 灯光编辑改变相关签名，这是开销差异的原因。

| 质量档 | 阴影每面 | 探针每面 | 平面反射分辨率 |
|---|---|---|---|
| Low | 384² | 64² | 窗口宽高 1/4 |
| Medium | 512² | 128² | 窗口宽高 1/2 |
| High | 1024² | 256² | 窗口宽高 1/1 |

Medium 下检测到资产或光源编辑时临时切到 Low 辅助采样，停止编辑 10 帧后恢复；主视图始终保持窗口分辨率。

## ✅ 验证结果

| 验证对象 | 结果 | 适用范围 |
|---|---|---|
| BVH / 独立三角形参考 | 270 / 270（1.34×10⁻⁷） | 变换与非均匀缩放 |
| 硬阴影解析对照 | IoU 96.24% – 99.62% | 五方向简化测试场景 |
| 平面反射解析对照 | 1.62 – 2.93 px | 三方向简化镜面场景 |
| 环境探针采集 | 6 / 6 通过 | 六方向实际目标 |
| 照片地标重投影 | 5.90 – 22.06 px | 人工标注点 |
| GPU 线性 GGX / 标量 BRDF | 相对误差 2.01×10⁻⁵ | 材质专项 |

<details>
<summary><b>硬阴影五方向 IoU 明细</b></summary>

| 光源方向 | IoU | 参考区域像素数 |
|---|---:|---:|
| 左侧 | 98.92% | 95,681 |
| 右侧 | 98.90% | 95,681 |
| 后方 | 99.00% | 58,870 |
| 低角度 | 99.62% | 149,271 |
| 顶部 | 96.24% | 19,456 |

卷积对象为 CPU 参考射线与解析盒体求交产生的遮挡区域，不把软阴影半透明像素混入硬阴影精度评价。

</details>

<details>
<summary><b>核心测试明细</b></summary>

| 测试项 | 结果 / 最大误差 |
|---|---|
| BVH 对独立世界三角形参考 | 270/270；1.34×10⁻⁷ |
| 360° 连续环绕 / 正交基 | PASS；3.03×10⁻⁷ |
| 环绕距离保持 | PASS；4.17×10⁻⁶ |
| 闭合环绕位姿 | PASS；4.34×10⁻⁶ |
| 正交观察射线平行 | PASS；5.96×10⁻⁸ |
| 子网格共享父变换 | PASS |
| 保存 / 加载几何与材质 | PASS；8.13×10⁻¹² |
| 失败加载 / 保存异常 | 保持场景并保留原文件；PASS |

</details>

<details>
<summary><b>透明、阴影与材质专项数值</b></summary>

| 项目 | 数值 |
|---|---|
| RGB 透明阴影衰减 | 最大通道误差 0.0001102 |
| 同路径加入不透明层 | 透射 RGB = (0, 0, 0) |
| 光源半径 0 / 0.025 / 0.1 m | 部分可见像素 0 / 2,867 / 12,351 |
| 透明平板 IOR=1、零吸收 | 与背景最大线性误差 0 |
| 非单位 IOR | 改变 265,408 像素 |
| 选定吸收 | 红通道比约 0.3777，绿通道 1 |
| 高能量 HDR 强度比 | 19.9917，最大线性值 1.1738 |
| 全黑接收测试 | 中心线性 RGB = (0, 0, 0) |

</details>

## 🎮 界面与交互

<a href="assets/ui.jpg"><img src="assets/ui.jpg" width="760" alt="完整界面"></a>

<table align="center">
  <tr>
    <td align="center" width="50%"><img src="assets/transform.jpg" alt="完整资产变换"><br><sub>整件资产变换：子网格随父 Group 保持相对关系</sub></td>
    <td align="center" width="50%">
      <table>
        <tr><td><code>Alt</code> + 左键 / 中键</td><td>环绕观察</td></tr>
        <tr><td><code>Ctrl</code> + 拖动</td><td>平移视图</td></tr>
        <tr><td>滚轮</td><td>缩放</td></tr>
        <tr><td>左键点击</td><td>选择完整 Group</td></tr>
        <tr><td><code>Shift</code> + 拖动</td><td>移动资产（<code>Ctrl+Shift</code> 保持高度）</td></tr>
        <tr><td>右侧 Assets</td><td>平移 / 旋转 / 缩放</td></tr>
        <tr><td>右侧 Lights</td><td>位置、颜色、强度、半径、投影开关</td></tr>
        <tr><td>Camera</td><td>切换预设机位（含 Underside）</td></tr>
        <tr><td><code>F1</code> / <code>F12</code></td><td>隐藏界面 / 导出视口</td></tr>
      </table>
    </td>
  </tr>
</table>

## 🚀 快速开始

**运行**：Windows x64、OpenGL 3.3 及以上；解压后保留目录结构，双击 `运行场景.cmd`。

**重新生成资产**（可选）：

```bash
python -m pip install -r tools/requirements.txt
python tools/generate_scene.py
python tools/prepare_materials.py
```

**编译**：安装 VS 2022 C++ 桌面开发组件、Windows SDK、CMake 3.24+，双击 `编译项目.cmd`，或：

```bash
cmake -S source -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

依赖（`source/deps`）：Eigen、GLFW、GLAD、Dear ImGui、Assimp、spdlog、nlohmann_json、stb；C++20。

## 📁 目录结构

```text
.
├── 运行场景.cmd / dandelion.exe        # 启动入口与可执行程序
├── 编译项目.cmd / source/              # 源码与编译入口（CMake + VS2022）
├── scene/                              # 程序化生成的几何与材质
│   ├── *.obj, materials.mtl
│   └── textures/                       # albedo / normal / rough 贴图
├── resources/                          # 着色器、图标与字体
├── photos/                             # 七张参考照片
├── previews/                           # 场景总览与七张对照图
├── assets/                             # README 配图
├── tools/                              # 几何生成与材质预处理脚本
├── layout.json / photo_cameras.json    # 估计尺寸、摆放与照片机位
├── asset_manifest.json 等              # 资产与材质来源说明
└── LICENSES/                           # 第三方许可与署名
```

## ⚠️ 局限与说明

- 几何与材质：尺寸依赖外部假定尺度与照片比例；局部形状、手柄轮廓、靠垫厚度、纸巾折褶仍有差距；亮度归一化不是材质测量。
- 相机：内参和位姿是人工标注约束下的估计，主点固定图像中心；LookAt 的 target 长度不代表真实拍摄距离。
- 光学近似：局部探针有视差、透明反射在辅助采集中缺失；PET 与水体是受限的屏幕空间近似，缺少完整多层介质传输与焦散；透明阴影合并区间不能精确处理所有空腔。
- 性能：资产编辑与灯光编辑平均帧率低于 30 FPS 目标；未做独立算法消融。
- 项目未包含房间重建、碰撞检测或物理仿真；界面中的 Simulate 页签来自原生框架。

## 📚 参考与许可

- 框架：[XJTU-Graphics/dandelion](https://github.com/XJTU-Graphics/dandelion)，MPL-2.0；
- GGX 微表面理论：Walter et al., *Microfacet Models for Refraction through Rough Surfaces*, EGSR 2007；
- 软阴影思路：NVIDIA, *Integrating Realistic Soft Shadows Into Your Game Engine*（PCSS）；
- OpenGL 3.3 Core Profile Specification；
- 题目还参考了 TabletopGen、ShapeR 公开项目，但**未使用**其权重或生成资产；
- 第三方依赖许可保留在 `LICENSES/` 与 `source/deps/`，Dandelion 的 LICENSE 与 CREDITS 保留在 `source/`；
- 新增建模与渲染代码由 AI 辅助开发；七张照片由小组成员拍摄。
