import { readFileSync, statSync, writeFileSync } from "node:fs";

const deviceName = "Lyrics Notepad.amxd";
const patcherFile = new URL("LyricsNotepad.maxpat", import.meta.url);
const patcher = JSON.parse(readFileSync(patcherFile, "utf8"));

function deviceChunk(tag, data) {
  const header = Buffer.alloc(8);
  header.write(tag, 0, "ascii");
  header.writeUInt32LE(data.length, 4);
  return Buffer.concat([header, data]);
}

function archiveChunk(tag, data) {
  const header = Buffer.alloc(8);
  header.write(tag, 0, "ascii");
  header.writeUInt32BE(header.length + data.length, 4);
  return Buffer.concat([header, data]);
}

function archiveNumber(value) {
  const number = Buffer.alloc(4);
  number.writeUInt32BE(value);
  return number;
}

function fileEntry({ name, type, bytes, source, flags }, offset) {
  const nameLength = Buffer.byteLength(name, "ascii") + 1;
  const filename = Buffer.alloc(Math.ceil(nameLength / 4) * 4);
  filename.write(name, "ascii");

  // The Max directory uses the classic Mac epoch, January 1, 1904.
  const timestamp = Math.floor(statSync(source).mtimeMs / 1000) + 2082844800;
  return archiveChunk("dire", Buffer.concat([
    archiveChunk("type", Buffer.from(type, "ascii")),
    archiveChunk("fnam", filename),
    archiveChunk("sz32", archiveNumber(bytes.length)),
    archiveChunk("of32", archiveNumber(offset)),
    archiveChunk("vers", archiveNumber(0)),
    archiveChunk("flag", archiveNumber(flags)),
    archiveChunk("mdat", archiveNumber(timestamp)),
  ]));
}

const files = [{
  name: deviceName,
  type: "JSON",
  bytes: Buffer.from(`${JSON.stringify(patcher, null, 2)}\n\0`, "utf8"),
  source: patcherFile,
  flags: 0x11,
}];
for (const { name, type } of patcher.patcher.dependency_cache) {
  const source = new URL(type === "mx64" ? `build/windows/${name}` : name, import.meta.url);
  files.push({ name, type, source, bytes: readFileSync(source), flags: 0 });
}

const archiveHeader = Buffer.alloc(16);
archiveHeader.write("mx@c", "ascii");
archiveHeader.writeUInt32BE(archiveHeader.length, 4);
let offset = archiveHeader.length;
const entries = files.map((file) => {
  const entry = fileEntry(file, offset);
  offset += file.bytes.length;
  return entry;
});
archiveHeader.writeBigUInt64BE(BigInt(offset), 8);

const device = Buffer.concat([
  deviceChunk("ampf", Buffer.from("aaaa", "ascii")),
  deviceChunk("meta", Buffer.from([7, 0, 0, 0])),
  deviceChunk("ptch", Buffer.concat([
    archiveHeader,
    ...files.map(({ bytes }) => bytes),
    archiveChunk("dlst", Buffer.concat(entries)),
  ])),
]);

writeFileSync(new URL(deviceName, import.meta.url), device);
