# FFmpeg for TeaVM, single threaded

FFmpeg 9.1 for Java in the browser, with no real threads. It works in an HTML file you just double click.

Newer FFmpeg won't run without threads, and browsers only allow those on sites that send special headers. Here all of FFmpeg's threads take turns inside one web worker instead, so it doesn't need any of that. It's slower than [ffmpeg-teavm](https://github.com/ReflexNextgen/ffmpeg-teavm), which uses real ones.

It has x264 and VP8 in it. This isn't made by or connected to the FFmpeg project.

## Using it

Everything is in `dist/ffmpeg-single.js`. Load it, or paste it into your page in a `<script>`.

```java
FFmpeg.load("ffmpeg-single.js");

FFmpegProcess process = FFmpeg.process("-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1280x720", "-r", "60", "-i", "-",
        "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p", "out.mp4").start();
process.write(frame);
process.waitFor();
byte[] video = process.file("out.mp4");
```

`write` sends to FFmpeg's stdin and waits when it falls behind. For normal files use `process.input("in.mp4", data)` before `start()`. What FFmpeg prints is in `process.log()`.

Needs Chrome or Edge 137 or newer. Output is kept in memory until it's done, so really long videos can run out.

## TeaVM

Made for JavaScript output. On newer TeaVM turn on `asyncEnabled`.

## Building FFmpeg

You need Emscripten 7.0.5, Node and Linux, Mac or WSL. The auto build does it too.

```
bash native/build.sh
```

`native/threads.c` is the part that makes the threads take turns.

## License

GPL 3, because x264 is GPL. FFmpeg, x264 and libvpx are built with no changes, `native/build.sh` has the exact versions and where they come from.
