# Scotty3D A1 光栅化学习笔记

这份笔记整理 T3～T5 的核心逻辑，补充 T2 和 T6 的衔接。目标是能解释：一个三角形怎样变成屏幕上带纹理的像素，以及代码中的每个数据为什么存在。

先看数字例子，再看代码。文中的片段用于解释各步骤，需要放在对应函数及作用域里，不是逐段拼接就能运行的完整实现。

## 1 先把整条流程串起来

```text
三角形的三个顶点
每个顶点带有位置、纹理坐标、法线
        ↓ 顶点着色、裁剪、透视除法和视口变换
得到屏幕上的三个顶点 va、vb、vc
        ↓ 遍历包围盒，判断 pixel 中心是否被覆盖
为覆盖位置创建 Fragment
        ↓ 插值
填入位置、深度、属性、属性导数
        ↓ emit_fragment
深度测试 → 着色 → 颜色混合 → 写入 framebuffer
```

T3 解决三角形覆盖和 Flat 模式；T4 解决深度测试与混合；T5 解决 Smooth、Correct 模式下的属性及导数。实际运行时，T5 的插值发生在生成 fragment 的过程中，位于 T4 的深度测试之前。作业编号不等于运行顺序。

## 2 Pixel 与 fragment 是什么

Pixel 是图像中的一个格子。当前单采样阶段，pixel `(3,5)` 的采样位置是中心 `(3.5,5.5)`。

Fragment 是某个图形在这个位置产生的一份候选绘制数据。它表达的是：“我想画到这里，我在这里的深度和属性是这些。”它不保证最后可见。

```text
三角形 A 覆盖 pixel (3,5) → fragment A，z = 0.2
三角形 B 覆盖 pixel (3,5) → fragment B，z = 0.7
```

同一个 pixel 可以收到多个 fragment。深度测试决定哪些通过，颜色混合决定通过后怎样更新颜色。

| 字段 | 存什么 | 回答什么问题 |
| --- | --- | --- |
| `frag.fb_position` | 屏幕 x、y 和深度 z | 画在哪里，离相机多远 |
| `frag.attributes` | 纹理 UV、法线等 | 怎样计算这个位置的颜色 |
| `frag.derivatives` | 指定属性沿屏幕 x、y 的变化率 | 旁边的属性变化多快 |

`emit_fragment(frag)` 在当前管线中先把数据收集起来，后面再做深度测试、着色和混合。创建 fragment 不等于立即更新屏幕。

### 两套坐标同时存在

```text
屏幕位置 (x,y) = (100.5,200.5) → 画到哪个 pixel
纹理位置 (u,v) = (0.25,0.75)   → 从图片哪里取颜色
```

可以把纹理想成墙上的海报，把屏幕图像想成你拍的照片。照片中的位置对应海报上的某个位置，两者不是同一套坐标。

UV 常用归一化坐标，0～1 对应图片的宽高范围；实际坐标也可以超出这个范围，如何处理由纹理采样方式决定。

当前 Lambertian 的片元属性顺序如下。别的着色器可以定义不同含义。

| 属性编号 | 内容 | 当前是否需要导数 |
| --- | --- | --- |
| 0 | 纹理 u | 是 |
| 1 | 纹理 v | 是 |
| 2 | 法线 x | 否 |
| 3 | 法线 y | 否 |
| 4 | 法线 z | 否 |

外层 x、y 循环遍历 pixel；属性循环的 i 遍历当前 fragment 的属性。i 是编号，`attributes.size()` 才是属性数量。

## 3 T3 怎样判断要画哪些 pixel

### 包围盒先缩小范围

取三个顶点的坐标最小值和最大值。下界向下取整，上界向上取整，然后用左闭右开的循环。

```cpp
Vec2 a = va.fb_position.xy();
Vec2 b = vb.fb_position.xy();
Vec2 c = vc.fb_position.xy();

int min_x = int(std::floor(std::min({a.x, b.x, c.x})));
int max_x = int(std::ceil(std::max({a.x, b.x, c.x})));
int min_y = int(std::floor(std::min({a.y, b.y, c.y})));
int max_y = int(std::ceil(std::max({a.y, b.y, c.y})));

for (int y = min_y; y < max_y; ++y) {
    for (int x = min_x; x < max_x; ++x) {
        Vec2 center{float(x) + 0.5f, float(y) + 0.5f};
        // 判断 center 是否被三角形覆盖
    }
}
```

例如 x 范围是 2.1～4.7，循环检查编号 2、3、4，中心是 2.5、3.5、4.5。不需要再给上界加 1。这个包围盒可能多检查少量位置，最终由包含判断筛选。

三角形看的是 pixel 中心是否被覆盖，不要求覆盖整个 pixel。它也不使用 T2 的 diamond-exit rule。

### 用三条边检查内外

```cpp
auto edge = [](Vec2 const& a, Vec2 const& b, Vec2 const& point) {
    return (b.x - a.x) * (point.y - a.y)
         - (b.y - a.y) * (point.x - a.x);
};
```

这是二维叉积的标量结果。在 x 向右、y 向上的坐标系里：正数表示点在有向边的左侧，负数表示右侧，零表示在边所在的直线上。

对 A→B、B→C、C→A 都检查一次：

```cpp
float e0 = edge(a, b, center);
float e1 = edge(b, c, center);
float e2 = edge(c, a, center);
```

对非退化三角形，内部点的三个结果同号。全正或全负取决于顶点排列顺序；正负混合则在外面。恰好为零的情况留给共享边规则处理。

### Winding 是顶点顺序

Winding 不是真的旋转三角形，而是描述沿传入的顶点顺序走一圈的方向。

```text
A = (0,0)，B = (2,0)，C = (0,2)
A → B → C：逆时针
A → C → B：顺时针
```

```cpp
float area = edge(a, b, c);
if (area == 0.0f) return;
float winding = area > 0.0f ? 1.0f : -1.0f;
```

这里变量 `area` 实际是两倍有向面积。正数表示逆时针，负数表示顺时针。零表示退化，可以不产生 fragment。

```cpp
float s0 = winding * e0;
float s1 = winding * e1;
float s2 = winding * e2;
```

逆时针乘 +1，顺时针乘 −1，使“内侧”统一为正数。保留原始 e0、e1、e2，后面插值要用。

### Top left 让共享边只画一次

两个三角形共享边时，如果 pixel 中心恰好落在边上，必须只由其中一个提交。

| 简单处理方式 | 共享边上会怎样 |
| --- | --- |
| 两边都严格大于零 | 都排除，可能留缝 |
| 两边都大于等于零 | 都包含，重复绘制 |
| Top-left 规则 | 由其中一个包含 |

统一成逆时针之后，在本项目 y 向上的坐标系中，向下的边属于左侧边界，水平向左的边是顶边。想象沿左边界向下走，三角形内部在你的左手边，也就是屏幕右侧。

```cpp
auto is_top_left = [winding](Vec2 const& start, Vec2 const& end) {
    float dx = winding * (end.x - start.x);
    float dy = winding * (end.y - start.y);
    return dy < 0.0f || (dy == 0.0f && dx < 0.0f);
};

bool include_ab = is_top_left(a, b);
bool include_bc = is_top_left(b, c);
bool include_ca = is_top_left(c, a);
```

这些布尔值只回答“边上的点归不归我”，不直接决定画整个 pixel。循环内还要检查三条边：

```cpp
bool pass_ab = s0 > 0.0f || (s0 == 0.0f && include_ab);
bool pass_bc = s1 > 0.0f || (s1 == 0.0f && include_bc);
bool pass_ca = s2 > 0.0f || (s2 == 0.0f && include_ca);
bool inside = pass_ab && pass_bc && pass_ca;
```

每条边的逻辑都是：在内侧，通过；在外侧，失败；在边上，看是否允许包含。三条边全部通过才画。

**浮点数的问题。** 真正偏离边的点本就应该按正负号处理；数学上在边上的点也可能因舍入而不等于零。当前浮点实现不是所有极端情况都稳健。直接加一个 epsilon 会把边变成窄带，并非自动解决问题。更严格的实现可使用固定精度的屏幕坐标和足够宽的整数边函数。

## 4 重心插值的几何意义

点 P 把三角形 ABC 分成 PBC、PCA、PAB 三块。用小三角形的面积除以大三角形的面积，就得到三个权重。

```text
wa = 面积 PBC / 面积 ABC
wb = 面积 PCA / 面积 ABC
wc = 面积 PAB / 面积 ABC
wa + wb + wc = 1
```

A 的权重为什么对应 PBC？P 到达 A 时，PBC 就是整个 ABC，wa=1；P 落在 A 的对边 BC 上时，PBC 面积为零，wa=0。

不能把它简单理解为到顶点的欧氏距离比例。更准确地说，wa 与 P 到对边 BC 的有向距离成比例。

```cpp
float wa = e1 / area; // 对应 edge(b, c, center)
float wb = e2 / area; // 对应 edge(c, a, center)
float wc = e0 / area; // 对应 edge(a, b, center)
```

分子和分母都是两倍有向面积，相除时倍数抵消。顺序反过来，分子分母同时变号，权重不变，因此这里不用再乘 winding。

数字例子：

```text
A=(0,0)，B=(4,0)，C=(0,4)，P=(1,1)
wa=0.5，wb=0.25，wc=0.25

0.5×A + 0.25×B + 0.25×C = (1,1) = P
```

这些权重还原了 P 的位置。如果三个顶点的屏幕深度分别为 0.2、0.6、0.8，那么 P 的深度是：

```text
z = 0.5×0.2 + 0.25×0.6 + 0.25×0.8 = 0.45
```

把屏幕空间三角形想成有三个高度的一块平板，z 插值算的是 P 处的高度。

```cpp
float z = wa * va.fb_position.z
        + wb * vb.fb_position.z
        + wc * vc.fb_position.z;
```

Flat 也要插值 z。“Flat”在这里约束的是 attributes，不意味着所有位置的深度一样。

## 5 T4 谁能留下以及怎样更新颜色

### 深度测试

本项目 framebuffer 深度通常在 0～1，较小的值更近。Depth_Less 要求新深度严格小于旧深度。

```cpp
if (!(f.fb_position.z < fb_depth)) {
    continue;
}
```

普通有效深度下，写成 `if (f.fb_position.z >= fb_depth)` 也一样。前一种还会丢弃 NaN。等深度不能通过。

`continue` 会跳过当前 fragment 后面的深度更新、着色和颜色写入。通过且允许写深度时，框架执行 `fb_depth = f.fb_position.z`。

### 颜色和 opacity 从哪里来

```cpp
Program::shade_fragment(parameters,
    f.attributes, f.derivatives,
    &sf.color, &sf.opacity);
```

这里传入两个输出地址，着色器把结果写进 sf.color 和 sf.opacity。Lambertian 使用插值后的 UV 查询纹理，用法线计算光照，不透明度来自 parameters.opacity，默认值为 1。

```cpp
Spectrum& fb_color = framebuffer.color_at(x, y, 0);
```

fb_color 是已有颜色的引用。给它赋值就是修改 framebuffer。

### 三种混合方式

```cpp
// Replace：替换
fb_color = sf.color;

// Add：保留旧颜色，加上新颜色的贡献
fb_color = fb_color + sf.color * sf.opacity;

// Over：新颜色覆盖一部分，旧颜色保留剩下的部分
fb_color = sf.color * sf.opacity
         + fb_color * (1.0f - sf.opacity);
```

以一个颜色分量为例：旧值 0.3，新值 0.8，不透明度 0.5。

```text
Replace = 0.8
Add     = 0.3 + 0.8×0.5 = 0.7
Over    = 0.8×0.5 + 0.3×0.5 = 0.55
```

Over 的不透明度为 1 时，全用新颜色；为 0 时，保留旧颜色。注释说旧颜色已预乘自己的 alpha，因此不再额外乘旧 alpha，但仍乘新 fragment 的透过比例 `1-opacity`。

## 6 T5 属性怎样从 Flat 变成 Smooth

三个模式复用覆盖判断、top-left 和屏幕 z 插值，区别主要是属性和导数。

Flat 复制第一个顶点的属性：

```cpp
frag.attributes = va.attributes;
frag.derivatives.fill(Vec2(0.0f, 0.0f));
```

Smooth 用屏幕上的重心权重混合每个属性：

```cpp
for (size_t i = 0; i < frag.attributes.size(); ++i) {
    frag.attributes[i] = wa * va.attributes[i]
                       + wb * vb.attributes[i]
                       + wc * vc.attributes[i];
}
```

i=0 时混合 u，i=1 时混合 v，后面分别混合法线分量。同一组权重用在不同的属性上。

例如 uA=0、uB=1、uC=0，权重为 0.2、0.5、0.3，则当前 u=0.5。法线插值之后，Lambertian 着色器会将其归一化再参与光照。

## 7 Correct 修正了什么

透视投影会做除以 w 的操作，因此屏幕上的距离比例与原来三维表面上的比例不同。近处的一段看起来长，远处同样长的一段看起来短。

假设一条边的两个端点：

```text
A：u=0，w=1，inv_w=1
B：u=1，w=2，inv_w=0.5
```

屏幕上选正中间，权重各为 0.5。Smooth 算出 u=0.5，但正确的表面位置是从 A 到 B 的三分之一处。

Correct 先按 1/w 调整权重，再归一化：

```text
A 临时权重 = 0.5×1   = 0.5
B 临时权重 = 0.5×0.5 = 0.25
总和 = 0.75

A 修正权重 = 0.5/0.75  = 2/3
B 修正权重 = 0.25/0.75 = 1/3
u = (2/3)×0 + (1/3)×1 = 1/3
```

它不移动 pixel，而是修正该 pixel 对应纹理的哪个位置。若所有顶点的 w 相等，Correct 就退化成 Smooth。

```cpp
float denominator = wa * va.inv_w
                  + wb * vb.inv_w
                  + wc * vc.inv_w;

for (size_t i = 0; i < frag.attributes.size(); ++i) {
    float numerator = wa * va.attributes[i] * va.inv_w
                    + wb * vb.attributes[i] * vb.inv_w
                    + wc * vc.attributes[i] * vc.inv_w;
    frag.attributes[i] = numerator / denominator;
}
```

这里修正的是属性。`frag.fb_position.z` 已经是投影后的屏幕深度，仍使用前面的线性插值，不再套一次属性的修正公式。

立方体的一个面由两个三角形拼成。Smooth 的纹理值在共享边上可以连续，但变化方向或速度在对角线两侧可能不同，所以格子会弯折。Correct 恢复平面的透视对应关系后，纹理排列更自然。

## 8 导数就是属性变化多快

属性值回答“这里是多少”，导数回答“往旁边移动，变化多快”。

```text
屏幕位置      (2.5,1.5) → (3.5,1.5)
纹理 u            0.2  →  0.3

Δu / Δx = (0.3 - 0.2) / 1 = 0.1
```

两个位置相距一个 pixel，因此差分直接用减法。这里 y 向上，上方是 `y+1`。

```cpp
frag.derivatives[0] = Vec2{du_dx, du_dy};
frag.derivatives[1] = Vec2{dv_dx, dv_dy};
```

数组下标选择属性，Vec2 的 x、y 选择屏幕方向。u、v 变化速度可能不同，因此必须分别算，不能用 fill 把 u 的导数写给所有属性。

### 辅助函数负责在另一个位置重新插值

`attribute_at(point, i)` 表示计算屏幕 point 处第 i 个属性。它先用 point 重新算重心权重，再按 Smooth 或 Correct 的公式求值。

```cpp
for (size_t i = 0; i < frag.derivatives.size(); ++i) {
    float here = attribute_at(center, i);
    float right = attribute_at(Vec2{center.x + 1.0f, center.y}, i);
    float top = attribute_at(Vec2{center.x, center.y + 1.0f}, i);
    frag.derivatives[i] = Vec2{right - here, top - here};
}
```

这段放在 `if (inside)` 内、emit 之前。旁边的位置只用于属性计算，即使超出三角形，也是在外推插值函数，不要给这些辅助位置提交 fragment。

当前代码采用上面的向前差分。Smooth 是线性函数，忽略舍入误差时，差分就是精确导数；Correct 是分式函数，相邻一像素差分只是近似。透视外推的分母接近零时还可能不稳定。后续可以改用解析导数，或研究题目建议的 2×2 像素块差分，不能把当前实现当作所有极端情况都验证过。

T6 会用 UV 的导数估计一个屏幕 pixel 对应多大一片纹理，据此选择合适的 mip 层。导数本身不会直接把画面变漂亮，后面的纹理采样必须使用它。

## 9 容易卡住的 C++ 写法

### Lambda 和作用域

```cpp
auto attribute_at = [&](Vec2 const& point, size_t i) {
    // 使用外面已经声明的 edge、a、b、c、area
    // 返回这里的属性值
};
```

`[&]` 按引用捕获当前可见的外部变量。辅助函数必须放在依赖变量声明之后；它不能看到后面另一个 if 分支内部的变量。普通参数放在圆括号里，不加尖括号。

### 同一个符号要结合上下文看

| 写法 | 含义 |
| --- | --- |
| `Pipeline<...>` | 尖括号中是模板参数 |
| `Pipeline<...>::rasterize_triangle(...)` | 调用这个类型的静态函数 |
| `Vec2 const& point` | 参数是只读引用 |
| `&sf.opacity` | 取地址，让着色器写入结果 |
| `[&]` | lambda 按引用捕获外部变量 |
| `flags & mask` | 按位与，不是取地址 |
| `flags & ~PipelineMask_Interp` | 清除插值方式对应的位 |
| `... | Pipeline_Interp_Flat` | 设置 Flat 模式，保留其他配置 |
| `if constexpr` | 编译时根据模板配置选择分支 |

模板已有 `PrimitiveType p` 时，不要再把 lambda 参数命名为 p，改成 point。这类模板参数重名是 C++ 本身不允许的，不只是普通的 `-Werror` 警告升级。

## 10 怎么验证自己写的结果

在项目根目录先编译，再测试；只运行构建不会执行测试。

```bash
node Maekfile.js
./Scotty3D --run-tests a1.task3.
./Scotty3D --run-tests a1.task4.
./Scotty3D --run-tests a1.task5.
```

测试日志中的 wrong data 要逐字段比较：位置、z、attributes、derivatives。T5 的测试只有全部匹配才标记找到预期 fragment，所以导数错误也可能同时出现 missing fragments。不要仅凭最后一句判断是漏画。

当前会话最近验证了 T3 的 6 个公开测试和 T5 的 5 个公开测试全部通过。这是那次运行的结果，不代表隐藏测试或后续编辑也通过。T2 仍是采样教学版，可能漏掉极短的菱形交叉；T5 的透视导数仍是差分近似。

### GUI 看的是哪个渲染器

```bash
./Scotty3D -s media/js3d/A1-cubes.js3d
```

打开后选择 Render → Open Render Window → Method 设为 Software Rasterize → 选择 Camera Instance → Start Render。

带网格的编辑视图使用 OpenGL，不直接展示学生软件光栅器。Render Image 内的输出才用于观察这些实现。

A1 cubes 示例从左到右展示线框、Flat、Smooth、Correct。比较后两个的斜面纹理，可以看到透视修正的作用。高频格子仍可能产生混叠，T6 的 mipmapping 会针对纹理缩小改善它，T7 则处理多采样。

## 11 回看代码时的顺序

先追一个 pixel，不要同时追整个场景：

1. 它的中心 `(x+0.5,y+0.5)` 为什么在三角形里？
2. 如果正好在共享边上，谁负责提交它？
3. 它的三个重心权重是多少？
4. 这些权重算出的深度、UV、法线是什么？
5. 往右和往上移动，UV 分别怎样变化？
6. 这个 fragment 是否更近？通过后怎样着色与混合？

可以先拿 A=(0,0)、B=(4,0)、C=(0,4)，自己算中心 P=(0.5,0.5)。权重应是 0.75、0.125、0.125。再令三个顶点的 u 为 0、1、0，则 P 的 Smooth u 为 0.125；向右移动一像素后，u 增加 0.25。

### 项目中的对应文件

- [A1 作业要求](A1.md)：T3～T5 的规格与评分范围。
- [pipeline.h](../src/rasterizer/pipeline.h)：Vertex、ClippedVertex、Fragment 和 Pipeline 的定义。
- [pipeline.cpp](../src/rasterizer/pipeline.cpp)：覆盖判断、插值、深度测试和混合。
- [programs.h](../src/rasterizer/programs.h)：属性编号、Lambertian 着色与 opacity 来源。
- [T3 测试](../tests/a1/test.a1.task3.raster.cpp) 与 [T5 测试](../tests/a1/test.a1.task5.cpp)：具体输入和预期数据。

整理日期：2026 年 9 月 8 日。
