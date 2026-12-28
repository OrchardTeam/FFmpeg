const queue = [];
let ended = false;
let program = null;

const send = (type, data, move) => self.postMessage({ type: type, ...data }, move || []);
const fail = (error) => send("failed", { message: String(error && error.message || error) });

async function unpack(text) {
    const raw = Uint8Array.from(atob(text), (c) => c.charCodeAt(0));
    const stream = new Blob([raw]).stream().pipeThrough(new DecompressionStream("gzip"));
    return WebAssembly.compile(await new Response(stream).arrayBuffer());
}

function take(size) {
    if (!queue.length) {
        return ended ? 0 : -1;
    }
    const data = queue[0];
    if (data.length > size) {
        queue[0] = data.subarray(size);
        send("read", { size: size });
        return data.subarray(0, size);
    }
    queue.shift();
    send("read", { size: data.length });
    return data;
}

function collect(FS, given) {
    const found = [];
    const walk = (path, prefix) => {
        for (const name of FS.readdir(path)) {
            if (name === "." || name === "..") {
                continue;
            }
            const full = path + "/" + name;
            if (FS.isDir(FS.stat(full).mode)) {
                walk(full, prefix + name + "/");
            } else if (!given.has(prefix + name)) {
                found.push({ name: prefix + name, data: FS.readFile(full) });
            }
        }
    };
    walk("/work", "");
    return found;
}

async function start(data) {
    const compiled = data.module || await unpack(data.wasm);
    if (!data.module) {
        send("module", { module: compiled });
    }
    let stop;
    const stopped = new Promise((done, fail) => stop = (error) => error && error.name === "ExitStatus" ? done(error.status) : fail(error));
    program = await createFFmpeg({
        instantiateWasm: (imports, done) => {
            WebAssembly.instantiate(compiled, imports).then((instance) => done(instance, compiled), fail);
            return {};
        },
        input: take,
        failed: stop,
        print: (line) => send("log", { line: line }),
        printErr: (line) => send("log", { line: line })
    });
    const FS = program.FS;
    const given = new Set();
    FS.mkdir("/work");
    for (const file of data.files) {
        const slash = file.name.lastIndexOf("/");
        if (slash > 0) {
            FS.mkdirTree("/work/" + file.name.slice(0, slash));
        }
        FS.writeFile("/work/" + file.name, file.data, { canOwn: true });
        given.add(file.name);
    }
    FS.chdir("/work");
    const run = async () => {
        try {
            return await program.callMain(data.args);
        } catch (error) {
            if (error && error.name === "ExitStatus") {
                return error.status;
            }
            throw error;
        }
    };
    const code = await Promise.race([run(), stopped]);
    const files = collect(FS, given);
    send("done", { code: code | 0, files: files }, files.map((file) => file.data.buffer));
}

self.onmessage = (event) => {
    const data = event.data;
    if (data.type === "start") {
        start(data).catch(fail);
        return;
    }
    if (data.type === "write") {
        queue.push(data.data);
    } else {
        ended = true;
    }
    if (program && program.inputReady) {
        program.inputReady();
    }
};
