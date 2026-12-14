# 城市的弧度  ·  City Arc Film

**20.08 秒，37 个地方细节，一条始终接得上的弧线。**

在琼海，渡船的木头、渔家的斗笠、青花瓷和花蟹的背甲，轮流托着同一个画面。到最后，留一句话约人去潭门吃海鲜。

[![琼海短片的前八秒，点击查看完整示例](cases/preview.gif)](cases/qionghai.mp4)

[琼海示例 MP4](cases/qionghai.mp4)　·　[海南十八市县案例](references/island.md)　·　[Skill 入口](SKILL.md)　·　[镜头清单格式](references/format.md)

## 装进 Codex

将这个仓库放进个人 Skills 目录，开启新会话后调用。已经克隆的项目可以直接用根目录里的 SKILL.md。

```sh
git clone https://github.com/Nic186186/city-arc-film.git ~/.codex/skills/city-arc-film
```

> 用 $city-arc-film 做《万宁的弧度》。第一镜给一块用旧的冲浪板，让我看见日月湾真实的浪和人。结尾邀我冲完浪去海边喝一杯。先看一支成片。

## 在本机跑出琼海

已在 macOS 验证。渲染用 Clang、libpng、libjpeg、FFmpeg 和 Python 3.10+。有这些工具可直接运行。未装命令行开发工具时先运行 `xcode-select --install`。Homebrew 环境可按需安装以下依赖。

```sh
cd ~/.codex/skills/city-arc-film
brew install ffmpeg pkg-config libpng jpeg-turbo
python3 -m venv .venv
source .venv/bin/activate
python3 -m pip install -r requirements.txt
python3 scripts/film.py --check
python3 scripts/film.py --preview --out contact.jpg
python3 scripts/film.py --out city.mp4
```

默认使用本机华文宋体。系统缺少这个字体时，先将 ARC_FONT 指向一份含简体中文字符的 TTF 或 OTF 文件，单字体文件将 ARC_REGULAR 和 ARC_BOLD 都设为 0。macOS 以外环境需自行准备支持 C++17 的 Clang 和字体。

只运行示例无需图像平台、联网或 API 密钥。更换城市时请准备新的在地实拍与微距素材，把 [工程清单](examples/qionghai/film.json) 复制到独立工作目录并替换内容。

```sh
python3 scripts/film.py my-city/film.json --audio my-city/score.m4a --out my-city/final.mp4
```

## 海南系列

![从海南十八个市县单片中各选一个镜头](cases/island.jpg)

第一排从文昌的排球，切到海口老爸茶的鸡公杯，再到儋州的千年古盐田。其余五排按[案例表](references/island.md)顺序排列。

## 素材说明

本项目从海南系列的制作实践中整理。剪辑节奏参考 Opus 5.5 Promo / Circular World Film 的曲面匹配方式。仓库使用独立整理的脚本和合成配乐，未附参考片、参考音乐、媒体实拍或系统字体。它是社区创作工具，与被参考的厂商无隶属关系。

示例使用生成素材演示工作流程，片中地貌和物件属于艺术表达。公开示例 MP4 为 720p 预览，脚本输出为 1080p。真实项目应核实地点、动作和素材使用范围。
