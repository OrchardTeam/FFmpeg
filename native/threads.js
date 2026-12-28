addToLibrary({
    $FF__deps: ["$stackRestore", "ff_next", "ff_sleep", "ff_stack", "ff_run"],
    $FF: {
        wake: [],
        idle: false,
        timer: 0,
        next() {
            FF.idle = false;
            clearTimeout(FF.timer);
            const id = _ff_next();
            if (id < 0) {
                FF.idle = true;
                const sleep = _ff_sleep();
                if (sleep >= 0) {
                    FF.timer = setTimeout(FF.next, sleep);
                }
                return;
            }
            const wake = FF.wake[id];
            if (wake) {
                FF.wake[id] = null;
                wake();
                return;
            }
            stackRestore(_ff_stack(id));
            _ff_run(id).then(FF.next, (error) => Module["failed"](error));
        }
    },
    ff_suspend__deps: ["$FF"],
    ff_suspend__async: true,
    ff_suspend: (id) => new Promise((wake) => {
        FF.wake[id] = wake;
        FF.next();
    }),
    ff_input__deps: ["$FF", "ff_wake_input"],
    ff_input__postset: "Module['inputReady'] = () => { _ff_wake_input(); if (FF.idle) { FF.next(); } };",
    ff_input: (to, size) => {
        const data = Module["input"](size);
        if (typeof data === "number") {
            return data;
        }
        HEAPU8.set(data, to);
        return data.length;
    }
});
