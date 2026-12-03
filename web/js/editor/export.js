// Export video: renders the show into a video file, frame by frame, so it plays smoothly anywhere (a video player on
// the projector's computer, full screen) however heavy the show is. Nothing has to keep up in real time: every frame is
// drawn exactly at its moment (videos are seeked to it), then encoded with the browser's own encoders (WebCodecs) and
// packed into a WebM file with the song (VP9 or VP8 picture, Opus sound).
//
// What is recorded: the timeline (keyframes, songs, pictures over time, lyrics). Videos play from the start of the show,
// following the timeline. Not recorded: live presets played by hand, and blackout.
import { applyTimeline, applyTextLines, pictureOf, isShown } from '../show.js';
import { audioClips } from '../timeline.js';
import { makeTarget, destroyTarget } from '../gl.js';

// ---------------------------------------------------------------- WebM (Matroska): elements with 8-byte sizes
const te = new TextEncoder();
function concat(parts) { let n = 0; for (const p of parts) n += p.length; const o = new Uint8Array(n); let at = 0; for (const p of parts) { o.set(p, at); at += p.length; } return o; }
function idBytes(id) { const n = id > 0xffffff ? 4 : id > 0xffff ? 3 : id > 0xff ? 2 : 1, b = new Uint8Array(n); for (let i = 0; i < n; i++) b[i] = (id / 2 ** (8 * (n - 1 - i))) & 255; return b; }
function sizeBytes(n) { const b = new Uint8Array(8); b[0] = 0x01; for (let i = 7, v = n; i >= 1; i--, v = Math.floor(v / 256)) b[i] = v % 256; return b; }
const el = (id, ...parts) => { const body = concat(parts.flat()); return concat([idBytes(id), sizeBytes(body.length), body]); };
const uint = (id, v) => { const b = new Uint8Array(8); for (let i = 7, x = v; i >= 0; i--, x = Math.floor(x / 256)) b[i] = x % 256; return el(id, b); };
const float = (id, v) => { const b = new Uint8Array(8); new DataView(b.buffer).setFloat64(0, v); return el(id, b); };
const str = (id, s) => el(id, te.encode(s));

// blocks: [{ track (1 video, 2 sound), ms, key, data }]; returns a Blob.
export function muxWebM({ width, height, videoCodec, audio, durationMs, blocks }) {
  const info = el(0x1549A966, uint(0x2AD7B1, 1000000), str(0x4D80, 'MapHappy'), str(0x5741, 'MapHappy'), float(0x4489, durationMs));
  const entries = [el(0xAE, uint(0xD7, 1), uint(0x73C5, 1), uint(0x83, 1), str(0x86, videoCodec), el(0xE0, uint(0xB0, width), uint(0xBA, height)))];
  if (audio) entries.push(el(0xAE, uint(0xD7, 2), uint(0x73C5, 2), uint(0x83, 2), str(0x86, 'A_OPUS'), el(0x63A2, audio.head), uint(0x56AA, audio.delayNs || 0), uint(0x56BB, 80000000),
    el(0xE1, float(0xB5, 48000), uint(0x9F, audio.channels))));
  const tracks = el(0x1654AE6B, entries);
  // clusters: a new one every few seconds (block times are 16-bit, relative to their cluster), starting at a picture keyframe when it can
  blocks.sort((a, b) => a.ms - b.ms || a.track - b.track);
  const clusters = [], cues = [];
  let cur = null;
  const close = () => { if (cur) clusters.push({ ms: cur.ms, bytes: el(0x1F43B675, uint(0xE7, cur.ms), cur.blocks) }); cur = null; };
  for (const b of blocks) {
    if (!cur || b.ms - cur.ms > 30000 || (b.track === 1 && b.key && b.ms - cur.ms >= 2000)) { close(); cur = { ms: b.ms, blocks: [] }; }
    const head = new Uint8Array(4); head[0] = 0x80 | b.track; new DataView(head.buffer).setInt16(1, b.ms - cur.ms); head[3] = b.key ? 0x80 : 0x00;
    cur.blocks.push(el(0xA3, head, b.data));
  }
  close();
  // where things are, so players can seek: a SeekHead at the start, Cues (one per cluster) at the end
  const seekEntry = (id, pos) => el(0x4DBB, el(0x53AB, idBytes(id)), uint(0x53AC, pos));
  const seekLen = el(0x114D9B74, seekEntry(0x1549A966, 0), seekEntry(0x1654AE6B, 0), seekEntry(0x1C53BB6B, 0)).length;
  let pos = seekLen + info.length + tracks.length;
  for (const c of clusters) { cues.push(el(0xBB, uint(0xB3, c.ms), el(0xB7, uint(0xF7, 1), uint(0xF1, pos)))); pos += c.bytes.length; }
  const cuesEl = el(0x1C53BB6B, cues);
  const seekHead = el(0x114D9B74, seekEntry(0x1549A966, seekLen), seekEntry(0x1654AE6B, seekLen + info.length), seekEntry(0x1C53BB6B, pos));
  const segmentBody = [seekHead, info, tracks, ...clusters.map(c => c.bytes), cuesEl];
  const segmentSize = segmentBody.reduce((n, p) => n + p.length, 0);
  const ebml = el(0x1A45DFA3, uint(0x4286, 1), uint(0x42F7, 1), uint(0x42F2, 4), uint(0x42F3, 8), str(0x4282, 'webm'), uint(0x4287, 4), uint(0x4285, 2));
  return new Blob([ebml, idBytes(0x18538067), sizeBytes(segmentSize), ...segmentBody], { type: 'video/webm' });
}

// ---------------------------------------------------------------- the show's length, and its sound
// From the start to the end of the last song, or of the last animation (plus a second).
export function showEnd(show) {
  let end = 0;
  for (const c of audioClips(show.timeline)) end = Math.max(end, c.start + c.duration);
  if (!end) for (const t of show.timeline.tracks) for (const c of t.clips || []) end = Math.max(end, c.start + c.duration + 1);
  return Math.max(1, end);
}

// The songs mixed as they play on the timeline (from `from` for `seconds`), at 48 kHz stereo; null without any.
async function mixSound(show, buffers, from, seconds) {
  const clips = audioClips(show.timeline).filter(c => buffers.has(c.asset));
  if (!clips.length) return null;
  const ctx = new OfflineAudioContext(2, Math.ceil(seconds * 48000), 48000);
  for (const c of clips) {
    const end = c.start + c.duration;
    if (end <= from || c.start >= from + seconds) continue;
    const skip = Math.max(0, from - c.start), src = ctx.createBufferSource(), gain = ctx.createGain();
    src.buffer = buffers.get(c.asset); gain.gain.value = c.gain;
    src.connect(gain).connect(ctx.destination);
    src.start(Math.max(0, c.start - from), c.offset + skip, c.duration - skip);
  }
  return ctx.startRendering();
}

async function pickVideoCodec(width, height, fps, only = null) {
  const bitrate = Math.round(Math.min(40e6, Math.max(2e6, width * height * fps * 0.2)));
  for (const [codec, mkv] of [['vp8', 'V_VP8'], ['vp09.00.41.08', 'V_VP9']].filter(([c]) => !only || only.includes(c))) {
    const config = { codec, width, height, bitrate, framerate: fps, latencyMode: 'quality' };
    try { if ((await VideoEncoder.isConfigSupported(config)).supported) return { config, mkv }; } catch { /* try the next */ }
  }
  throw new Error("This browser can't make video files: try a current Chrome or Edge.");
}

// OpusHead (what an Opus track starts with), for an encoder that doesn't give one.
function opusHead(channels, preSkip) {
  const b = new Uint8Array(19), v = new DataView(b.buffer);
  b.set(te.encode('OpusHead')); b[8] = 1; b[9] = channels; v.setUint16(10, preSkip, true); v.setUint32(12, 48000, true);
  return b;
}

async function encodeSound(buffer) {
  const channels = Math.min(2, buffer.numberOfChannels), out = [];
  let head = null, error = null;
  const enc = new AudioEncoder({
    output: (chunk, meta) => { const d = new Uint8Array(chunk.byteLength); chunk.copyTo(d); out.push({ track: 2, ms: Math.round(chunk.timestamp / 1000), key: true, data: d }); if (meta?.decoderConfig?.description && !head) head = new Uint8Array(meta.decoderConfig.description); },
    error: e => { error = e; },
  });
  const config = { codec: 'opus', sampleRate: 48000, numberOfChannels: channels, bitrate: 192000 };
  if (!(await AudioEncoder.isConfigSupported(config)).supported) return null;
  enc.configure(config);
  const per = 960 * 50;                                             // a second at a time
  for (let i = 0; i < buffer.length; i += per) {
    const n = Math.min(per, buffer.length - i), planes = new Float32Array(n * channels);
    for (let c = 0; c < channels; c++) planes.set(buffer.getChannelData(c).subarray(i, i + n), c * n);
    const data = new AudioData({ format: 'f32-planar', sampleRate: 48000, numberOfFrames: n, numberOfChannels: channels, timestamp: Math.round(i / 48 * 1000), data: planes });
    enc.encode(data); data.close();
  }
  await enc.flush(); enc.close();
  if (error) throw error;
  return { blocks: out, head: head || opusHead(channels, 312), channels };
}

// ---------------------------------------------------------------- the export
// ed: the editor. Options: fps, from, to (seconds; default the whole show), onProgress(fraction, secondsLeft),
// cancelled() (true stops it). Returns a Blob (video/webm), or null if cancelled.
export async function exportVideo(ed, { fps = 30, from = 0, to = showEnd(ed.show), onProgress = () => {}, cancelled = () => false, codecs = null, stats = {} } = {}) {
  const show = ed.show, gl = ed.gl, w = show.outW, h = show.outH;
  const seconds = Math.max(1 / fps, to - from), frames = Math.max(1, Math.round(seconds * fps));
  const { config, mkv } = await pickVideoCodec(w, h, fps, codecs);
  Object.assign(stats, { codec: config.codec, seek: 0, draw: 0, encode: 0 });
  for (const a of show.audioAssets.values()) {                      // songs not loaded yet (Play hasn't been pressed): decoded here, no sound output needed
    if (ed.clock.buffers.has(a.id)) continue;
    try { const r = await fetch(a.url || ed.files.resolve(a.path, a.path)); ed.clock.buffers.set(a.id, await new OfflineAudioContext(2, 1, 48000).decodeAudioData(await r.arrayBuffer())); }
    catch { /* a song that can't be read: the video is silent there */ }
  }
  const sound = await mixSound(show, ed.clock.buffers, from, seconds);
  const blocks = [];
  let error = null;
  const encoder = new VideoEncoder({
    output: chunk => { const d = new Uint8Array(chunk.byteLength); chunk.copyTo(d); blocks.push({ track: 1, ms: Math.round(chunk.timestamp / 1000), key: chunk.type === 'key', data: d }); },
    error: e => { error = e; },
  });
  encoder.configure(config);

  const media = [...show.media.values()], videos = media.filter(m => m.video), idOf = new Map([...show.media].map(([id, m]) => [m, id]));
  for (const v of videos) { v.exporting = true; v.video.pause(); }
  for (const m of media) if (!m.video && typeof m.time === 'number') m.time = from * (m.speed ?? 1);       // generators start where the export starts
  const seek = (v, t) => new Promise(resolve => {
    const el = v.video, d = el.duration;
    if (!Number.isFinite(d) || d <= 0) { resolve(); return; }
    const target = el.loop ? t % d : Math.min(t, d - 0.001);
    if (Math.abs(el.currentTime - target) < 0.25 / fps && el.readyState >= 2) { resolve(); return; }
    const done = () => { clearTimeout(timer); el.removeEventListener('seeked', done); resolve(); };
    const timer = setTimeout(done, 4000);                            // (a video that won't seek mustn't stop the export)
    el.addEventListener('seeked', done); el.currentTime = target;
  });
  ed.exporting = true;
  const flip = makeTarget(gl, w, h), pixels = new Uint8Array(w * h * 4);
  const started = performance.now();
  try {
    for (let i = 0; i < frames; i++) {
      if (cancelled() || error) break;
      const t = from + i / fps;
      applyTimeline(show, t);
      applyTextLines(show);
      const used = new Set(show.surfaces.filter(s => isShown(show, s)).map(s => pictureOf(show, s)));
      let tick = performance.now();
      for (const v of videos) if (used.has(idOf.get(v))) await seek(v, t * (v.speed > 0 ? v.speed : 1));          // videos follow the show's time
      stats.seek += performance.now() - tick; tick = performance.now();
      for (const m of media) m.update(i === 0 ? 0 : 1 / fps);
      ed.renderer.renderStage(ed.stageRT, show);
      // the stage turned the right way up (top row first) in a texture of its own, read back for the encoder
      // (reading the pixels is much quicker than letting the encoder take them from the page's canvas)
      gl.bindFramebuffer(gl.FRAMEBUFFER, flip.fbo); gl.viewport(0, 0, w, h);
      const blit = ed.stageView.blit;
      gl.useProgram(blit); gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, ed.stageRT.tex);
      gl.uniform1i(blit.u('uTex'), 0); gl.uniform4f(blit.u('uRect'), 0, h, w, -h);
      gl.bindVertexArray(ed.renderer.vao); gl.drawArrays(gl.TRIANGLES, 0, 3);
      gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, pixels);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      stats.draw += performance.now() - tick; tick = performance.now();
      const frame = new VideoFrame(pixels, { format: 'RGBA', codedWidth: w, codedHeight: h, timestamp: Math.round(i * 1e6 / fps), duration: Math.round(1e6 / fps) });
      encoder.encode(frame, { keyFrame: i % (fps * 2) === 0 });
      frame.close();
      while (encoder.encodeQueueSize > 6) await new Promise(r => setTimeout(r, 5));
      stats.encode += performance.now() - tick;
      if (i % 5 === 0) { const k = (i + 1) / frames, spent = (performance.now() - started) / 1000; onProgress(k * 0.97, spent / k - spent); await new Promise(r => setTimeout(r, 0)); }
    }
    await encoder.flush();
  } finally {
    encoder.close();
    destroyTarget(gl, flip);
    for (const v of videos) { v.exporting = false; }
    ed.exporting = false;
  }
  if (error) throw error;
  if (cancelled()) return null;
  onProgress(0.98, 1);
  const audio = sound ? await encodeSound(sound) : null;
  if (audio) blocks.push(...audio.blocks);
  onProgress(1, 0);
  return muxWebM({ width: w, height: h, videoCodec: mkv, audio, durationMs: seconds * 1000, blocks });
}
