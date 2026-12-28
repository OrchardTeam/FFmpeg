(() => {
    const WORKER = "@worker@";
    const WASM = "@wasm@";
    const ROOM = 32 << 20;
    let script = null;
    let module = null;

    class Process {
        constructor() {
            this.args = [];
            this.files = [];
            this.log = "";
            this.waiting = 0;
            this.result = null;
            this.error = null;
            this.wake = [];
        }

        input(name, data) {
            this.files.push({ name: name, data: this.copy(data) });
        }

        copy(data) {
            return Uint8Array.from(new Uint8Array(data.buffer || new Int8Array(data).buffer, data.byteOffset || 0, data.byteLength === undefined ? data.length : data.byteLength));
        }

        start() {
            if (typeof WebAssembly.Suspending !== "function") {
                throw new Error("FFmpeg needs Chrome or Edge 137 or newer");
            }
            script = script || URL.createObjectURL(new Blob([WORKER], { type: "text/javascript" }));
            this.worker = new Worker(script);
            this.worker.onerror = (event) => this.end(new Error(event.message || "ffmpeg crashed"));
            this.worker.onmessage = (event) => {
                const data = event.data;
                if (data.type === "log") {
                    this.log += data.line + "\n";
                } else if (data.type === "read") {
                    this.waiting -= data.size;
                    this.notify();
                } else if (data.type === "module") {
                    module = data.module;
                } else if (data.type === "done") {
                    this.result = data;
                    this.end(null);
                } else {
                    this.end(new Error(data.message));
                }
            };
            this.worker.postMessage({ type: "start", args: this.args, files: this.files, module: module, wasm: module ? null : WASM }, this.files.map((file) => file.data.buffer));
            this.files = [];
        }

        end(error) {
            if (this.worker) {
                this.worker.terminate();
                this.worker = null;
            }
            this.error = this.error || error;
            this.notify();
        }

        notify() {
            const list = this.wake;
            this.wake = [];
            list.forEach((each) => each());
        }

        async until(ready) {
            while (!this.error && !ready()) {
                await new Promise((wake) => this.wake.push(wake));
            }
            if (this.error) {
                throw this.error;
            }
        }

        async write(data) {
            await this.until(() => this.result || this.waiting < ROOM);
            if (this.result) {
                throw new Error("ffmpeg already exited with " + this.result.code);
            }
            const bytes = this.copy(data);
            this.waiting += bytes.length;
            this.worker.postMessage({ type: "write", data: bytes }, [bytes.buffer]);
        }

        async finish() {
            if (this.worker) {
                this.worker.postMessage({ type: "end" });
            }
            await this.until(() => this.result);
        }

        destroy() {
            if (!this.result) {
                this.end(new Error("stopped"));
            }
        }
    }

    window.FFmpegSingle = { Process: Process };
})();
