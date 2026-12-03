// A short test video, made in the browser (WebCodecs + a minimal WebM writer), so the tests need no video file:
// 3 s, 30 fps, 160 x 96, whose colour runs from green (rgb 0,255,128) at the start to red (255,0,128) at the end.
export async function makeVideo() {
  const W = 160, H = 96, FPS = 30, N = 90, chunks = [];
  const enc = new VideoEncoder({ output: c => { const d = new Uint8Array(c.byteLength); c.copyTo(d); chunks.push({ key: c.type === 'key', ms: Math.round(c.timestamp / 1000), d }); }, error: e => { throw e; } });
  enc.configure({ codec: 'vp8', width: W, height: H, bitrate: 300000, framerate: FPS });
  const c = new OffscreenCanvas(W, H), g = c.getContext('2d');
  for (let i = 0; i < N; i++) {
    const k = i / N; g.fillStyle = `rgb(${Math.round(255 * k)},${Math.round(255 * (1 - k))},128)`; g.fillRect(0, 0, W, H);
    const f = new VideoFrame(c, { timestamp: Math.round(i * 1e6 / FPS) }); enc.encode(f, { keyFrame: i % 30 === 0 }); f.close();
  }
  await enc.flush();
  // the WebM container (EBML): an element = its id, its size (8 bytes), its contents
  const num = (v, n) => { const b = []; for (let i = n - 1; i >= 0; i--) b.push(Math.floor(v / 2 ** (8 * i)) & 255); return b; };
  const el = (id, ...parts) => { const body = parts.flatMap(p => (typeof p === 'number' ? [p] : [...p])); return [...num(id, id > 0xffffff ? 4 : id > 0xffff ? 3 : id > 0xff ? 2 : 1), 0x01, ...num(body.length, 7), ...body]; };
  const uint = (id, v) => el(id, num(v, 4)), str = (id, s) => el(id, [...new TextEncoder().encode(s)]);
  const f64 = v => { const b = new Uint8Array(8); new DataView(b.buffer).setFloat64(0, v); return b; };
  const blocks = chunks.map(ch => el(0xA3, [0x81, ...num(ch.ms, 2), ch.key ? 0x80 : 0x00], ch.d));
  const file = [
    ...el(0x1A45DFA3, uint(0x4286, 1), uint(0x42F7, 1), uint(0x42F2, 4), uint(0x42F3, 8), str(0x4282, 'webm'), uint(0x4287, 2), uint(0x4285, 2)),
    ...el(0x18538067,
      el(0x1549A966, uint(0x2AD7B1, 1000000), el(0x4489, f64(N * 1000 / FPS))),
      el(0x1654AE6B, el(0xAE, uint(0xD7, 1), uint(0x73C5, 1), uint(0x83, 1), str(0x86, 'V_VP8'), el(0xE0, uint(0xB0, W), uint(0xBA, H)))),
      el(0x1F43B675, uint(0xE7, 0), ...blocks)),
  ];
  return new File([new Uint8Array(file)], 'clip.webm', { type: 'video/webm' });
}
