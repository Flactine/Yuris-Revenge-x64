# 建筑阴影深度图导出

把整个工具目录放在 Depth-Anything-V2 旁边，两个 CMD 启动器会优先使用它的 .venv。也可用环境变量 `YR_DEPTH_PYTHON` 指定 Python 3.11 以上解释器路径。依赖 NumPy 和 Pillow，3D 转换另需 opencv-python。转换本身用 CPU，无需加载模型权重。

| 启动器 | 输入 | 默认输出 |
| --- | --- | --- |
| Export-3D.cmd | 双击读取用户下载目录的 3d.7z，也可以拖入 7z、GLB 或 GLB 文件夹 | 3D/YRDepth.bin |
| Export-AI.cmd | 双击读取相邻 Depth-Anything-V2/output，也可以拖入灰度 PNG 或预测结果文件夹 | AI/YRDepth.bin |

两个启动器会在输入文件所在目录或输入文件夹的上一级、用户下载目录查找 `原版建筑深度图包.zip`。找到后按原版建筑注册名取得画布和锚点，转换成功后用新高度替换对应条目，保留包内其余建筑。每次独立从原包开始，两个输出互不合并。没有原包时仅输出本次转换的建筑，GLB 需要配置画布或提供带透明通道的参考图。

**游戏只需要一份 YRDepth.bin**。放到游戏根目录或已加载的 MIX，重新进入对局，按 Home 打开 Scene，开启 Shadows 并调整 Time。若测试目录已有同名文件，放入新文件会替换旧版本。工具不会自动写入游戏目录。

同目录的 YRDepth.json 记录本次转换的建筑、尺寸、偏移和标定参数。YRDepth-heights 下是引擎编码的灰度图，0 表示无样本，1 到 255 对应距地面 0 到 254 像素。每次导出会覆盖同名文件，当前清单以 JSON 为准。coverage 是原图不透明区域中获得高度的比例，不能说明高度精度。

## 3D 输入

支持 ComfyUI 这类 Y 轴朝上、单节点单网格、已应用变换、带索引三角面的 GLB 2.0。7z 输入通过 Windows 自带的 bsdtar 顺序读取。其他导出器如有多个对象，需要先合并并应用变换，关闭几何压缩。

模型用 30° 正交相机匹配轮廓。船厂匹配时排除水面。中文别名见 shadow_inputs.py 的 ALIASES，机场默认跳过。自制建筑推荐直接用注册名作为文件名，必要时用下方 JSON。若 iou 偏低或对称建筑朝向错误，可手动指定 yaw。0° 镜头位于 +Z 方向，90° 位于 +X。

## 本地 AI 输入

将与建筑画布对齐的透明 PNG，例如 GACNST.png，拖入 DepthBatch.cmd，推理完成后运行 Export-AI.cmd。文件夹模式递归读取 `*.depth.png`，能识别 `GACNST.png.depth.png` 和 `GACNST-source.png.depth.png`。单文件也可直接用 `GACNST.png` 灰度图。原版包中用作推理输入的是各建筑的 `*-source.png`。

仅接收 8 或 16 位单通道灰度。0 为背景，默认越亮越近。反向灰度用 `--invert`。原版图与参考画布一致时，从有效参考样本拟合比例和地面截距。自制图默认按居中的完整 SHP 画布估算。裁剪图须提供偏移。相对深度无法保证真实尺度，尤其是悬挑、细塔和透明结构。更换原版同名素材时，请用自定义 size 和 offset 避免套用原图标定。

## 批处理与自定义配置

在工具目录中运行，Python 脚本默认只打包本次输入，`--merge` 要求存在参考包并保留其他条目。CMD 默认尝试合并。原版 ZIP 本身也可以直接用 build_shadow_depth.py 转换。

```powershell
.\Export-3D.cmd 'F:\模型' --config '.\buildings.json' --reference 'F:\原版建筑深度图包.zip'
.\Export-AI.cmd 'F:\预测' --config '.\buildings.json' -o 'F:\测试\YRDepth.bin'
```

配置文件用 UTF-8 编码。键是源文件去掉扩展名和预测后缀后的名字，示例数值需按素材调整。

```json
{
  "实验室": {"id":"MYLAB", "sprite":"lab.png", "offset":[-85,-118], "yaw":315},
  "MYTOWER": {"size":[120,160], "offset":[-60,-80], "depth_span":110},
  "不使用": {"skip":true}
}
```

- id 为建筑注册名，最长 15 个 ASCII 字符。同一次输入中 ID 重复会停止打包。
- sprite 为原始透明画布，路径相对于 JSON。size 为宽高。offset 是图像左上角相对引擎建筑绘制点的像素偏移，向右和向下为正。
- GLB 可设置 scale（每模型单位的像素数）、origin（模型原点在图上的像素坐标）和 ground（模型地面 Y）。同时提供 yaw、scale 和 origin 可跳过自动匹配。
- AI 可设置 depth_span（远近端距离差，以像素计）、ground_intercept（地面截距）和 invert。高度等于截距减去像素中心行号乘 cos(30°)，再加归一化近度乘 depth_span 的一半。
