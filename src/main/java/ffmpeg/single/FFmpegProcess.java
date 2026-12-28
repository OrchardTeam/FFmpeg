package ffmpeg.single;

import java.io.IOException;
import java.io.OutputStream;

import org.teavm.interop.Async;
import org.teavm.interop.AsyncCallback;
import org.teavm.jso.JSBody;
import org.teavm.jso.JSObject;

public final class FFmpegProcess {
    private final JSObject process = create();

    FFmpegProcess(String[] args) {
        for (String arg : args) {
            addArg(process, arg);
        }
    }

    public FFmpegProcess input(String name, byte[] data) {
        addInput(process, name, data);
        return this;
    }

    public FFmpegProcess start() throws IOException {
        if (!FFmpeg.supported()) {
            throw new IOException("FFmpeg needs Chrome or Edge 137 or newer");
        }
        startProcess(process);
        return this;
    }

    public void write(byte[] data) throws IOException {
        writeData(process, data);
    }

    public OutputStream getOutputStream() {
        return new OutputStream() {
            @Override
            public void write(int b) throws IOException {
                write(new byte[] {(byte) b}, 0, 1);
            }

            @Override
            public void write(byte[] data, int offset, int length) throws IOException {
                byte[] part = new byte[length];
                System.arraycopy(data, offset, part, 0, length);
                FFmpegProcess.this.write(part);
            }
        };
    }

    public int waitFor() throws IOException {
        finish(process);
        return code(process);
    }

    public void destroy() {
        stop(process);
    }

    public String log() {
        return log(process);
    }

    public String[] files() {
        String[] names = new String[count(process)];
        for (int i = 0; i < names.length; i++) {
            names[i] = name(process, i);
        }
        return names;
    }

    public byte[] file(String name) throws IOException {
        for (int i = 0, count = count(process); i < count; i++) {
            if (name(process, i).equals(name)) {
                return data(process, i);
            }
        }
        throw new IOException("FFmpeg didn't make " + name + "\n" + log());
    }

    @Async
    private static native void writeData(JSObject process, byte[] data) throws IOException;

    private static void writeData(JSObject process, byte[] data, AsyncCallback<Void> callback) {
        startWrite(process, data, () -> callback.complete(null), message -> callback.error(new IOException(message)));
    }

    @Async
    private static native void finish(JSObject process) throws IOException;

    private static void finish(JSObject process, AsyncCallback<Void> callback) {
        startFinish(process, () -> callback.complete(null), message -> callback.error(new IOException(message)));
    }

    @JSBody(script = "return new window.FFmpegSingle.Process();")
    private static native JSObject create();

    @JSBody(params = {"process", "arg"}, script = "process.args.push(arg);")
    private static native void addArg(JSObject process, String arg);

    @JSBody(params = {"process", "name", "data"}, script = "process.input(name, data);")
    private static native void addInput(JSObject process, String name, byte[] data);

    @JSBody(params = "process", script = "process.start();")
    private static native void startProcess(JSObject process);

    @JSBody(params = {"process", "data", "done", "failed"}, script = "process.write(data)"
            + ".then(function() { done(); }, function(error) { failed(String(error.message || error)); });")
    private static native void startWrite(JSObject process, byte[] data, FFmpeg.Done done, FFmpeg.Failed failed);

    @JSBody(params = {"process", "done", "failed"}, script = "process.finish()"
            + ".then(function() { done(); }, function(error) { failed(String(error.message || error)); });")
    private static native void startFinish(JSObject process, FFmpeg.Done done, FFmpeg.Failed failed);

    @JSBody(params = "process", script = "process.destroy();")
    private static native void stop(JSObject process);

    @JSBody(params = "process", script = "return process.log;")
    private static native String log(JSObject process);

    @JSBody(params = "process", script = "return process.result.code;")
    private static native int code(JSObject process);

    @JSBody(params = "process", script = "return process.result ? process.result.files.length : 0;")
    private static native int count(JSObject process);

    @JSBody(params = {"process", "index"}, script = "return process.result.files[index].name;")
    private static native String name(JSObject process, int index);

    @JSBody(params = {"process", "index"}, script = "var bytes = process.result.files[index].data; return new Int8Array(bytes.buffer, bytes.byteOffset, bytes.length);")
    private static native byte[] data(JSObject process, int index);
}
