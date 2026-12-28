package ffmpeg.single;

import java.io.IOException;

import org.teavm.interop.Async;
import org.teavm.interop.AsyncCallback;
import org.teavm.jso.JSBody;
import org.teavm.jso.JSFunctor;
import org.teavm.jso.JSObject;

public final class FFmpeg {
    private FFmpeg() {
    }

    public static void load(String url) throws IOException {
        if (!loaded()) {
            loadScript(url);
        }
    }

    @JSBody(script = "return !!window.FFmpegSingle;")
    public static native boolean loaded();

    @JSBody(script = "return typeof WebAssembly.Suspending === 'function';")
    public static native boolean supported();

    public static FFmpegProcess process(String... args) {
        if (!loaded()) {
            throw new IllegalStateException("call FFmpeg.load first");
        }
        return new FFmpegProcess(args);
    }

    @Async
    private static native void loadScript(String url) throws IOException;

    private static void loadScript(String url, AsyncCallback<Void> callback) {
        addScript(url, () -> callback.complete(null), () -> callback.error(new IOException("couldn't load " + url)));
    }

    @JSBody(params = {"url", "done", "failed"}, script = "var element = document.createElement('script');"
            + "element.src = url; element.onload = function() { done(); }; element.onerror = function() { failed(); };"
            + "document.head.appendChild(element);")
    private static native void addScript(String url, Done done, Done failed);

    @JSFunctor
    interface Done extends JSObject {
        void run();
    }

    @JSFunctor
    interface Failed extends JSObject {
        void run(String message);
    }
}
