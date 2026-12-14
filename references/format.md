# 清单和渲染器

完整例子在 [琼海工程](../examples/qionghai/film.json)。复制到工作目录后修改。图片、片段从清单所在目录解析。文件需在本地，支持中文和空格。

## 根字段

|字段|含义|
|---|---|
|city|市县名，如琼海|
|subtitle|片头一句话，含标点最多 19 字|
|invitation|两个字符串的数组，每句最多 7 字|
|scenes|依序排列 37 个独立镜头，首项是全景静帧|
|closing_video|可选对象，包含 clip、in、credit。留出完整的 4.08 秒和下方题字空间。省略则回到首镜|

一个首镜和一个全景内镜可以这样写。

```json
{"label":"琼海的弧度","image":"river.jpg","effect":"water","ink":"light","credit":"生成示例 · 万泉河意象"}
```

```json
{"label":"潭门港","image":"harbour.jpg","foreground":"rail.png","crest":730,"y":201,"credit":"实拍者、出处与许可，前景为另制图像"}
```

一张微距底片或一段现场视频可以这样写。

```json
{"label":"海鲜粥","image":"set2.jpg","grid":[4,2,7],"effect":"steam","credit":"生成微距"}
```

```json
{"label":"日月湾冲浪","clip":"surf.mp4","in":1.24,"y":160,"credit":"摄制者、来源和可用范围"}
```

## 镜头字段

- label 为题字。首镜写完整片名，含“的弧度”共不超过 8 字。内镜最多 7 字，短切尽量 2–4 字。
- image 为 JPEG 或 PNG，输入前展平透明度和旋转标记，面积不超过 2,073,600 像素。单张优先用 1920 × 1080。普通内镜请提供已经有弧线的照片或微距。打开预览确认取景。
- foreground 是可选的单独近景。只适用于底部材质较厚、弧边和背景区分清晰的照片。程序从明暗突变估计上缘，复杂枝叶和带人的前景请先做成单张完整构图。
- grid 为行数、列数、从零开始的格号，按行从左向右。单张图省略。存在 foreground 时，grid 用于前景。多格主要用来匹配剪辑，小物质纹理和地标优先单张高分辨率。
- crest 是弧顶高度的像素目标，范围 395–904。y 是镜内题字中心高度，范围 110–968。首镜用 ink 的 dark 或 light 控制标题颜色。内镜自动取色。
- effect 可用 still、water、steam、breeze、birds、sunset。still 仍有轻推和高光。water 面向下方水面，适合全景底图。birds 只给首尾开阔天空。steam、breeze 用于微距。sunset 限接近画面中部偏左的太阳，实际位置不符就换 still。实拍运动片段使用源动作。
- clip 与 image 二选一。源片由 in 指定秒数开始，自动转为每秒 25 帧，居中取 16:9 并按 1280×720 读入。先计算可用长度，不能让画面跨过原片剪点。现场声音不会进入成片。
- credit 需写实际来源。渲染会检查文件存在和素材格号是否重复，画面和署名本身仍须人工比对。

## 时间与音轨

每镜时长等于 [相邻切点](../assets/cuts.json) 的差除以 25。第 400 帧与第 433 帧依次出现两句邀请，默认第 476 帧重新露出主标题。连续视频结尾保留第二句。

默认配乐可用下列命令重新合成。它完全由程序生成。换曲时把音乐从选定起始点裁好再传入 --audio。

```sh
python3 scripts/cue.py assets/cuts.json tide.wav
python3 scripts/film.py --audio tide.wav --out demo-new.mp4
```

从输出提取单独封面和分镜。

```sh
ffmpeg -ss 0.5 -i city.mp4 -frames:v 1 -q:v 2 cover.jpg
python3 scripts/film.py --preview --out contact.jpg
```
