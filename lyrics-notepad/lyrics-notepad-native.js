inlets = 1;
outlets = 1;

const lyricsPatcher = this.patcher;
const footerHeight = 46;
const editButtonWidth = 46;
const followButtonWidth = 42;
const lyricFontSize = 18;
const detailFontSize = 11;
const measure = new MGraphics(1, 1);
measure.select_font_face("Microsoft YaHei UI");
measure.set_font_size(lyricFontSize);
const editValue = new Dict();
const paintTask = new Task(draw, this);
const shapes = { rectangle: 0, text: 1, disc: 2, ring: 3, line: 4, triangle: 5, roundedRectangle: 6 };

let lyricsStore, timingStore, song, observer, playStateObserver;
let open = false;
let width = 0;
let height = 0;
let redrawQueued = false;
let lines = [""];
let stamps = [null];
let timeline = [];
let selected = 0;
let playing = -1;
let transportPlaying = false;
let followEnabled = false;
let beat = NaN;
let recording = false;
let target = -1;
let recorded = -1;
let edit = null;
let status = "";
let scroll = 0;
let dragScroll = false;
let layout = null;
let pendingReveal = null;

function initialize() {
    lyricsStore = lyricsPatcher.getnamed("lyrics");
    timingStore = lyricsPatcher.getnamed("lyricsTiming");
    if (!song) song = new LiveAPI(null, "live_set");
    if (open && !edit) restore();
}

function popup_opened() {
    if (open) return;
    open = true;
    if (lyricsStore) restore();
    redraw();
}

function popup_closed() {
    open = false;
    if (edit) finishEdit();
    recording = false;
    target = recorded = -1;
    paintTask.cancel();
    redrawQueued = false;
    width = height = 0;
    followTransport();
}

function resize(w, h) {
    width = w;
    height = h;
    redraw();
}

function redraw() {
    if (!open || redrawQueued) return;
    redrawQueued = true;
    paintTask.schedule(0);
}

function textOf(object) {
    const value = object.getvalueof();
    return Array.isArray(value) ? value.join(" ") : String(value ?? "");
}

function splitText(text) {
    return text.replace(/\r\n?/g, "\n").split("\n");
}

function restore() {
    lines = splitText(textOf(lyricsStore));
    let stored = [];
    try { stored = JSON.parse(textOf(timingStore) || "[]"); } catch { /* The text stays readable if timing data is damaged. */ }
    stamps = lines.map((_, i) => Number.isFinite(stored?.[i]?.beat) && typeof stored[i].label === "string" ? stored[i] : null);
    selected = Math.min(selected, lines.length - 1);
    status = "";
    reindex();
}

function save() {
    const text = lines.join("\n");
    const timing = JSON.stringify(stamps);
    if (textOf(lyricsStore) !== text) lyricsStore.setvalueof(text);
    if (textOf(timingStore) !== timing) timingStore.setvalueof(timing);
}

function rebase(oldLines, oldTimes, newLines) {
    let first = 0;
    while (first < Math.min(oldLines.length, newLines.length) && oldLines[first] === newLines[first]) first++;
    let previousEnd = oldLines.length;
    let nextEnd = newLines.length;
    while (previousEnd > first && nextEnd > first && oldLines[previousEnd - 1] === newLines[nextEnd - 1]) {
        previousEnd--;
        nextEnd--;
    }
    const count = Math.min(previousEnd - first, nextEnd - first);
    return [...oldTimes.slice(0, first + count), ...Array(nextEnd - first - count).fill(null), ...oldTimes.slice(previousEnd)];
}

function beginEdit(line = -1) {
    if (!lyricsStore || recording || transportPlaying || edit) return;
    const value = line < 0 ? lines.join("\n") : lines[line];
    edit = { line, original: lines.slice(), times: stamps.slice(), value };
    editValue.parse(JSON.stringify({ text: value }));
    outlet(0, "edit", editValue.name, line < 0 ? 1 : 0);
    followTransport();
    redraw();
}

function msg_dictionary(document) {
    if (!edit || transportPlaying) return;
    const value = document.text.replace(/\r\n?/g, "\n");
    if (value === edit.value) return;
    edit.value = value;
    const changed = splitText(value);
    if (edit.line < 0) {
        lines = changed;
        stamps = rebase(edit.original, edit.times, lines);
    } else {
        const index = edit.line;
        lines = edit.original.slice();
        lines.splice(index, 1, ...changed);
        stamps = edit.times.slice();
        stamps.splice(index, 1, edit.times[index], ...Array(changed.length - 1).fill(null));
    }
    selected = Math.min(selected, lines.length - 1);
    save();
    reindex();
}

function finishEdit() {
    edit = null;
    if (open) outlet(0, "finish_edit");
    followTransport();
    redraw();
}

function editor_failed() {
    edit = null;
    status = "Lyrics editor unavailable";
    followTransport();
    redraw();
}

function nextLyric(start) {
    return lines.findIndex((line, i) => i >= start && line.trim().length > 0);
}

function toggleRecord() {
    if (edit || !lyricsStore) return;
    if (recording) {
        recording = false;
        target = recorded = -1;
    } else {
        target = nextLyric(selected);
        if (target < 0) return;
        recording = true;
        recorded = -1;
        playing = -1;
    }
    status = "";
    layout = null;
    followTransport();
    reveal(recording ? -1 : playing >= 0 ? playing : selected);
}

function advance() {
    if (edit || !lyricsStore) return;
    if (!recording) {
        if (selected < lines.length - 1) reveal(++selected);
        return;
    }
    if (target < 0) return;
    const captured = Number(song?.get("current_song_time"));
    const position = String(song?.call("get_current_beats_song_time"));
    const parts = position.match(/(-?\d+)\.(\d+)\.(\d+)/);
    if (!Number.isFinite(captured) || !parts) {
        status = "Live position unavailable";
        redraw();
        return;
    }
    status = "";
    stamps[target] = { beat: captured, label: parts.slice(1).map(Number).join(".") };
    recorded = selected = target;
    target = nextLyric(target + 1);
    save();
    reindex();
    reveal(recorded);
}

function reindex() {
    timeline = stamps.flatMap((stamp, i) => stamp ? [{ beat: stamp.beat, i }] : [])
        .sort((a, b) => a.beat - b.beat || a.i - b.i);
    layout = null;
    followTransport();
    redraw();
}

function followTransport() {
    const hasLiveSet = open && Number(song?.id);
    if (hasLiveSet && !playStateObserver) {
        transportPlaying = Number(song.get("is_playing")) === 1;
        playStateObserver = new LiveAPI((change) => {
            if (change[0] !== "is_playing") return;
            transportPlaying = Number(change[1]) === 1;
            if (transportPlaying && edit) finishEdit();
            else redraw();
        }, "live_set");
        playStateObserver.property = "is_playing";
    } else if (!hasLiveSet && playStateObserver) {
        playStateObserver.id = 0;
        playStateObserver = null;
        transportPlaying = false;
    }

    if (hasLiveSet && !recording && !edit && timeline.length) {
        if (!observer) {
            observer = new LiveAPI((change) => {
                if (change[0] === "current_song_time") followBeat(Number(change[1]));
            }, "live_set");
            observer.property = "current_song_time";
        }
        followBeat(Number(song.get("current_song_time")));
    } else {
        if (observer) observer.id = 0;
        observer = null;
        playing = -1;
    }
}

function followBeat(value) {
    if (!open || recording || edit || !Number.isFinite(value)) return;
    beat = value;
    let lo = 0;
    let hi = timeline.length;
    while (lo < hi) {
        const middle = (lo + hi) >>> 1;
        if (timeline[middle].beat <= beat) lo = middle + 1;
        else hi = middle;
    }
    const row = lo > 0 ? timeline[lo - 1].i : -1;
    if (playing !== row) {
        playing = row;
        if (row >= 0) reveal(row);
        else redraw();
    }
}

function wrap(text, limit) {
    if (measure.text_measure(text)[0] <= limit) return [text];
    const wrapped = [];
    let row = "";
    for (const char of text) {
        if (row && measure.text_measure(row + char)[0] > limit) {
            const gap = row.lastIndexOf(" ");
            if (gap > 0 && char !== " ") {
                wrapped.push(row.slice(0, gap));
                row = row.slice(gap + 1);
            } else {
                wrapped.push(row);
                row = "";
            }
        }
        row += char;
    }
    wrapped.push(row);
    return wrapped;
}

function getLayout(w) {
    if (layout?.width === w) return layout;
    const rows = [];
    let y = 10;
    for (let i = 0; i < lines.length; i++) {
        if (recording && recorded < 0 && target === i) {
            const height = 54;
            rows.push({ i: -1, y, height });
            y += height;
        }
        const wrapped = wrap(lines[i], Math.max(32, w - 50));
        const timestamp = recording ? stamps[i]?.label : undefined;
        const height = 14 + wrapped.length * 25 + (timestamp ? 15 : 0);
        rows.push({ i, y, height, wrapped, timestamp });
        y += height;
    }
    layout = { width: w, rows, content: y + 10 };
    return layout;
}

function maxScroll() {
    return Math.max(0, (layout?.content ?? 0) - (height - footerHeight));
}

function reveal(index) {
    pendingReveal = index;
    redraw();
}

function isFollowingPlayback() {
    return followEnabled && transportPlaying && playing >= 0;
}

function blend(fg, bg, ratio) {
    return [0, 1, 2].map((channel) => bg[channel] + (fg[channel] - bg[channel]) * ratio).concat(1);
}

function rgb(color) {
    return color.slice(0, 3).reduce((value, channel) => value * 256 + Math.round(channel * 255), 0);
}

function drawEditIcon(line, y, color) {
    const x = editButtonWidth / 2;
    if (edit) {
        line(x - 7, y, x - 2, y + 5, color);
        line(x - 2, y + 5, x + 8, y - 6, color);
    } else {
        line(x - 7, y + 7, x - 6, y + 2, color);
        line(x - 6, y + 2, x + 4, y - 8, color);
        line(x + 4, y - 8, x + 8, y - 4, color);
        line(x + 8, y - 4, x - 2, y + 6, color);
        line(x - 2, y + 6, x - 7, y + 7, color);
        line(x + 1, y - 5, x + 5, y - 1, color);
    }
}

function drawReturnIcon(line, x, y, color) {
    line(x + 8, y - 7, x + 8, y + 2, color);
    line(x + 8, y + 2, x - 8, y + 2, color);
    line(x - 3, y - 3, x - 8, y + 2, color);
    line(x - 8, y + 2, x - 3, y + 7, color);
}

function draw() {
    redrawQueued = false;
    if (!open || width <= 0 || height <= 0) return;
    const w = width;
    const h = height;
    const commands = [];
    function fill(x, y, w, h, color) {
        commands.push({ shape: shapes.rectangle, position: [x, y, w, h], color: rgb(color) });
    }
    function label(text, x, y, size, color) {
        if (text) commands.push({ shape: shapes.text, position: [x, y, 0, 0], weight: size, color: rgb(color), text });
    }
    function line(x, y, endX, endY, color) {
        commands.push({ shape: shapes.line, position: [x, y, endX, endY], weight: 1.7, color: rgb(color) });
    }
    function roundMark(x, y, radius, color, stroke = false) {
        commands.push({ shape: stroke ? shapes.ring : shapes.disc, position: [x, y, radius, 0], weight: 1.7, color: rgb(color) });
    }
    const body = Math.max(0, h - footerHeight);
    const bg = max.getcolor("live_control_text_bg");
    const ink = max.getcolor("live_control_fg");
    const dark = bg.slice(0, 3).reduce((a, b) => a + b) < 1.5;
    const playbackLevel = dark ? 1 : 0;
    const playbackBackground = [playbackLevel, playbackLevel, playbackLevel, 1];
    const playbackText = [1 - playbackLevel, 1 - playbackLevel, 1 - playbackLevel, 1];
    const red = dark ? [1, 0.49, 0.53, 1] : [0.71, 0.16, 0.21, 1];
    const muted = blend(ink, bg, 0.67);
    const dimmedLyric = blend(ink, bg, 0.42);
    const disabled = blend(ink, bg, 0.35);
    if (!edit) {
        const frame = getLayout(w);
        const maxOffset = Math.max(0, frame.content - body);
        if (isFollowingPlayback()) {
            const row = frame.rows[playing];
            scroll = row.y + (row.height - body) / 2;
        } else {
            if (pendingReveal !== null) {
                const row = frame.rows.find(({ i }) => i === pendingReveal);
                if (row && row.y < scroll) scroll = row.y;
                else if (row && row.y + row.height > scroll + body) scroll = row.y + row.height - body;
            }
            scroll = Math.min(Math.max(0, scroll), maxOffset);
        }
        pendingReveal = null;
        for (const row of frame.rows) {
            const y = row.y - scroll;
            if (y + row.height <= 0 || y >= body) continue;
            const isPlaying = !recording && playing >= 0 && row.i === playing;
            const isRecording = recording && (row.i < 0 || row.i === recorded);
            if (isPlaying || isRecording || (!recording && row.i === selected)) {
                const highlight = isPlaying ? playbackBackground : blend(isRecording ? red : ink, bg, isRecording ? 0.16 : 0.09);
                fill(10, y, Math.max(0, w - 28), row.height, highlight);
            }
            const firstContent = commands.length;
            if (row.i < 0) {
                const prompt = "Click";
                label(prompt, 20, y + 22, lyricFontSize, ink);
                drawReturnIcon(line, 35 + measure.text_measure(prompt)[0], y + 15, ink);
                label("when you hear the beginning of a line", 20, y + 39, detailFontSize, muted);
            } else {
                const passed = followEnabled && row.i < playing;
                const lyricColor = isPlaying ? playbackText : (passed ? dimmedLyric : ink);
                row.wrapped.forEach((part, i) => label(part, 20, y + 22 + 25 * i, lyricFontSize, lyricColor));
                if (row.timestamp) {
                    label(row.timestamp, 20, y + 14 + row.wrapped.length * 25, detailFontSize, muted);
                }
            }
            for (let i = firstContent; i < commands.length; i++) {
                commands[i].rowCenter = y + row.height / 2;
            }
        }
        if (lines.length === 1 && !lines[0]) label("Paste or type lyrics", 20, 32, 16, muted);
        if (maxOffset > 0) {
            const thumb = Math.max(20, body * body / frame.content);
            const position = Math.min(1, Math.max(0, scroll / maxOffset));
            fill(w - 9, (body - thumb) * position, 4, thumb, blend(ink, bg, 0.40));
        }
    }
    fill(0, body, w, footerHeight, bg);
    fill(0, body, w, 1, blend(ink, bg, 0.22));
    const center = body + 23;
    const editColor = transportPlaying ? disabled : (recording ? muted : ink);
    drawEditIcon(line, center, editColor);
    const followX = editButtonWidth + followButtonWidth / 2;
    if (followEnabled) {
        commands.push({
            shape: shapes.roundedRectangle,
            position: [followX - 14, center - 14, 28, 28],
            weight: 3,
            color: rgb(max.getcolor("live_control_selection"))
        });
    }
    const followColor = followEnabled ? max.getcolor("live_control_fg_on") : ink;
    const halfGlyphWidth = 11;
    const tipX = followX + 2.5;
    const dotRadius = 1.15;
    const secondDotX = followX + halfGlyphWidth - dotRadius;
    // Keep the visible gap on each side of the first dot equal.
    const firstDotX = (tipX + secondDotX - dotRadius) / 2;
    fill(followX - halfGlyphWidth, center - 1, 8, 2, followColor);
    commands.push({ shape: shapes.triangle, position: [tipX, center, tipX - 7, 6], color: rgb(followColor) });
    roundMark(firstDotX, center, dotRadius, followColor);
    roundMark(secondDotX, center, dotRadius, followColor);
    if (status && w > 320) label(status, editButtonWidth + followButtonWidth + 3, center + 4, 11, muted);
    const canAdvance = recording ? target >= 0 : selected < lines.length - 1;
    const arrow = !edit && canAdvance ? ink : disabled;
    drawReturnIcon(line, w - 65, center, arrow);
    const canRecord = !edit && nextLyric(selected) >= 0;
    const recordColor = recording ? red : (canRecord ? ink : disabled);
    roundMark(w - 23, center, 9, recordColor, true);
    if (recording) fill(w - 26, center - 3, 6, 6, recordColor);
    else roundMark(w - 23, center, 5, recordColor);
    outlet_dictionary(0, { commands, foreground: rgb(ink), background: rgb(bg) });
}

function scrollToPointer(y) {
    scroll = Math.min(1, Math.max(0, y / (height - footerHeight))) * maxScroll();
    redraw();
}

function click(x, y) {
    if (!lyricsStore) return;
    if (y >= height - footerHeight) {
        if (x >= width - 44) toggleRecord();
        else if (x >= width - 87) advance();
        else if (x < editButtonWidth) {
            if (edit) finishEdit();
            else beginEdit();
        } else if (x < editButtonWidth + followButtonWidth) {
            followEnabled = !followEnabled;
            redraw();
        }
    } else if (!edit && x >= width - 14 && maxScroll() > 0) {
        if (!isFollowingPlayback()) {
            dragScroll = true;
            scrollToPointer(y);
        }
    } else if (!edit && !recording) {
        const row = layout?.rows.find((item) => scroll + y >= item.y && scroll + y < item.y + item.height);
        if (row && row.i >= 0) {
            selected = row.i;
            redraw();
        }
    }
}

function double_click(x, y) {
    if (y < height - footerHeight && x < width - 14) {
        click(x, y);
        beginEdit(selected);
    }
}

function drag(x, y) {
    if (dragScroll && !isFollowingPlayback()) scrollToPointer(y);
}

function drag_end() {
    dragScroll = false;
}

function wheel(x, y, delta) {
    if (!edit && !isFollowingPlayback() && y < height - footerHeight && delta) {
        scroll = Math.max(0, Math.min(maxScroll(), scroll - delta * 46));
        redraw();
    }
}
