#!/usr/bin/env python3
"""Render a local 37-scene city film. External assets are never fetched."""
import argparse
import hashlib
import json
import os
import shlex
import shutil
import subprocess as sp
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ASSETS = HERE.parent / "assets"
CUTS = json.loads((ASSETS / "cuts.json").read_text())
FF = ["ffmpeg", "-v", "error", "-nostdin", "-y"]
EFFECT = {"still": 0, "breeze": 1, "water": 2, "steam": 3, "sunset": 5, "birds": 6}
DEFAULT = HERE.parent / "examples" / "qionghai" / "film.json"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def compile_camera(folder):
    flags = shlex.split(sp.check_output(["pkg-config", "--cflags", "--libs", "libpng", "libjpeg"], text=True))
    cmd = ["clang++", "-O3", "-std=c++17"]
    if sys.platform == "darwin":
        cmd.append("-fblocks")
    sp.run(cmd + [str(HERE / "arc.cpp"), "-o", "camera"] + flags, cwd=folder, check=True)


def check_asset(path):
    require(path.is_file(), f"文件不存在 {path}")
    return path


def numeric(value, lo, hi):
    require(isinstance(value, int) and lo <= value <= hi, f"需要 {lo}–{hi} 的整数，收到 {value}")
    return value


def video_spec(path):
    return json.loads(sp.check_output(["ffprobe", "-v", "error", "-show_streams", "-of", "json", path]))["streams"]


def prepare(manifest, folder):
    parent = manifest.resolve().parent
    data = json.loads(manifest.read_text(encoding="utf-8-sig"))
    rows = data["scenes"]
    require(len(rows) == 37, "scenes 需要 37 项，片尾另行加入")
    title = data["city"] + "的弧度"
    require(rows[0]["label"] == title and len(title) <= 8, "首镜 label 应为城市名加‘的弧度’，总长最多八字")
    require(len(data["subtitle"]) <= 19, "副标题最多 19 字含标点")
    require(len(data["invitation"]) == 2, "邀请要分两拍")
    labels = [r["label"] for r in rows]
    require(all(0 < len(w.strip()) <= 7 for w in labels[1:] + data["invitation"]), "镜头题字和邀请每句限 1–7 字")
    files, seen, videos = {}, set(), []
    def link(key, image=True):
        if not key:
            return "-"
        path = check_asset((parent / key).resolve())
        if path in files:
            return files[path]
        suffix = path.suffix.lower().replace(".jpeg", ".jpg")
        if image:
            require(suffix in {".png", ".jpg"}, f"图片需 PNG 或 JPEG 格式 {path}")
            with Image.open(path) as im:
                require(32 <= min(im.size) and im.width * im.height <= 1920*1080, f"像素数超界 {path}")
                im.verify()
        name = "media" + str(len(files)) + suffix
        (folder / name).symlink_to(path)
        files[path] = name
        return name
    # The end climbs back to the opening during the last two seconds.
    frame = np.arange(400, 502)
    lift = 730 * np.clip((frame - 458) / 43, 0, 1) ** 2.62
    queue = [" ".join(f"{x:.4f}" for x in lift)]
    require("image" in rows[0], "首镜需要一张可作为片尾的全景图")
    for i, row in enumerate(rows + [data.get("closing_video") or rows[0]]):
        prefix = f"第 {i+1} 镜"
        require(row.get("credit","").strip(), prefix + " 缺 credit，请注明摄影来源或生成")
        require(bool(row.get("image")) != bool(row.get("clip")), prefix+" 应有 image 或 clip 其中一项")
        start,end = CUTS[i:i+2]
        fx = EFFECT[row.get("effect", "still")]
        fg, bg = "-", "-"
        cell = nr = nc = 0
        y = numeric(row.get("y", 270), 110, 968)
        target = numeric(row.get("crest", 675 if i in (0,37) else 550), 395, 904)
        if row.get("clip"):
            media = link(row["clip"], False)
            offset = float(row.get("in", 0))
            require(offset >= 0, "in 不能是负数")
            videos.append((media, offset, end-start))
            fx = 9 if i == 37 else 10
            ident = (media, offset)
        else:
            media = link(row["image"])
            if i in (0,37) or row.get("foreground"):
                bg = media
                fg = link(row.get("foreground"))
                if i in (0,37):
                    y = 250 if row.get("ink", "dark") == "dark" else 249
            else:
                fg = media
            if "grid" in row:
                require(fg != "-", prefix+" 全景请用独立文件")
                nr,nc,cell = row["grid"]
                numeric(nr,1,8)
                numeric(nc,1,8)
                numeric(cell,0,nr*nc-1)
                with Image.open(folder / fg) as im:
                    require(im.width//nc > 64 and im.height//nr > 36, prefix+" 格子过小")
            ident = (media,fg,nr,nc,cell)
        if i < 37:
            require(ident not in seen, prefix + " 重复素材")
            seen.add(ident)
        queue.append(f"{start} {end} {fg} {cell} {nr} {nc} {bg} {y} {fx} {target}")
    (folder / "labels").write_text(json.dumps([labels, data["subtitle"], data["invitation"]], ensure_ascii=False))
    (folder / "queue").write_text("\n".join(queue)+"\n")
    return videos


def feed_streams(process, videos, folder):
    with process.stdin as sink:
        for name, offset, count in videos:
            args = FF + ["-ss", str(offset), "-i", name, "-an", "-vf",
                         "fps=25,scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720",
                         "-frames:v", str(count), "-pix_fmt", "rgb24", "-f", "rawvideo", "-"]
            clip = sp.Popen(args, cwd=folder, stdout=sp.PIPE)
            try:
                for _ in range(count):
                    frame = clip.stdout.read(1280*720*3)
                    require(len(frame) == 1280*720*3, f"视频过短 {name} 从 {offset}s 起需要 {count} 帧")
                    sink.write(frame)
            finally:
                clip.stdout.close()
                clip.wait()
            require(clip.returncode == 0, "视频解码失败")


def verify(path):
    streams = video_spec(path)
    video = next(x for x in streams if x["codec_type"] == "video")
    audio = next(x for x in streams if x["codec_type"] == "audio")
    require([video["width"],video["height"],video["avg_frame_rate"]] == [1920,1080,"25/1"], "尺寸或帧率有误")
    require(abs(float(audio["duration"])-20.08)<.05, "请提供不少于 20.08 秒的配乐")
    raw = sp.check_output(FF + ["-xerror","-i",path,"-an","-vf","scale=96:54:flags=area","-pix_fmt","rgb24","-f","rawvideo","-"])
    frames = np.frombuffer(raw,np.uint8).reshape(-1,54,96,3).astype(np.float32)
    require(len(frames)==502,"视频帧数异常")
    dif = np.abs(np.diff(frames,axis=0)).mean((1,2,3))
    suspect = [i for i in CUTS[1:-1] if dif[i-1] < 3]
    return {"frames":len(frames),"weak_cuts":suspect,"sha256":hashlib.sha256(path.read_bytes()).hexdigest()}


def render(manifest, output, score, preview):
    output = output.resolve()
    require(not output.exists(),f"输出已存在，请换名 {output}")
    require(output.suffix.lower()==(".jpg" if preview else ".mp4"),"预览用 .jpg，成片用 .mp4")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="city-arc-",dir=output.parent) as tmp:
        folder = Path(tmp)
        media = prepare(manifest, folder)
        check_asset(Path(os.environ.get("ARC_FONT","/System/Library/Fonts/Supplemental/Songti.ttc")))
        compile_camera(folder)
        sp.run([sys.executable,HERE/"type.py",folder],check=True)
        target = folder / ("review.jpg" if preview else "film.mp4")
        cmd = FF+["-f","rawvideo","-s","1920x1080","-pix_fmt","rgb24","-framerate","25","-i","pipe:0"]
        if preview:
            cmd += ["-vf","scale=352:198,tile=5x8,format=yuvj420p","-frames:v","1","-q:v","2"]
        else:
            cmd += ["-i",check_asset(score.resolve()),"-t","20.08","-map","0:v","-map","1:a:0",
                    "-vf","scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
                    "-colorspace","bt709","-color_primaries","bt709","-color_trc","bt709",
                    "-c:v","libx264","-crf","18","-preset","veryfast","-c:a","aac","-b:a","224k",
                    "-movflags","+faststart"]
        camera = sp.Popen(["./camera",".",str(int(preview))],cwd=folder,stdin=sp.PIPE,stdout=sp.PIPE)
        encoder = sp.Popen(cmd+[target],stdin=camera.stdout)
        camera.stdout.close()
        try:
            feed_streams(camera,media,folder)
        finally:
            camera.wait()
            encoder.wait()
        require(camera.returncode==0 and encoder.returncode==0,"合成失败，请核对文件格式、时长和尺寸")
        if not preview:
            print(json.dumps(verify(target),ensure_ascii=False))
        target.rename(output)
        print(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest",nargs="?",type=Path,default=DEFAULT)
    parser.add_argument("--audio",type=Path,default=ASSETS/"tide.m4a")
    parser.add_argument("--out",type=Path,default=Path("city.mp4"))
    parser.add_argument("--preview",action="store_true")
    parser.add_argument("--check",action="store_true")
    args = parser.parse_args()
    if args.check:
        with tempfile.TemporaryDirectory() as temp:
            prepare(args.manifest,Path(temp))
        print("37 个独立镜头，素材和题字结构有效。视频长度在合成时校验。")
    else:
        render(args.manifest,args.out,args.audio,args.preview)


if __name__=="__main__":
    main()
