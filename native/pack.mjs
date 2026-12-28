import { readFileSync, writeFileSync } from "node:fs";
import { gzipSync } from "node:zlib";

const [glue, wasm, out] = process.argv.slice(2);
const web = new URL("../web/", import.meta.url);
const text = (value) => JSON.stringify(value).replaceAll("</", "<\\/").replaceAll("<!--", "<\\!--");
const worker = readFileSync(glue, "utf8") + "\n" + readFileSync(new URL("worker.js", web), "utf8");
const client = readFileSync(new URL("client.js", web), "utf8");
writeFileSync(out, client
    .replace("\"@worker@\"", () => text(worker))
    .replace("\"@wasm@\"", () => text(gzipSync(readFileSync(wasm), { level: 9 }).toString("base64"))));
