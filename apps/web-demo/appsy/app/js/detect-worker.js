/* Detección de piezas prefabricadas.
 * Estrategia: el relleno gris de cada pieza es la semilla; los contornos
 * rojo/verde del achurado se usan como barrera. Se combinan dos pasadas
 * (con y sin barrera) para cubrir piezas de ambas estimaciones.
 */
self.onmessage = (event) => {
  const started = performance.now();
  const { buffer, width, height } = event.data;
  const data = new Uint8ClampedArray(buffer);
  const N = width * height;

  const gray = new Uint8Array(N);
  const barrier = new Uint8Array(N);

  for (let i = 0, p = 0; i < N; i++, p += 4) {
    const r = data[p];
    const g = data[p + 1];
    const b = data[p + 2];
    const max = Math.max(r, g, b);
    const min = Math.min(r, g, b);
    const sat = (max - min) / (max || 1);
    const lum = 0.299 * r + 0.587 * g + 0.114 * b;
    if (lum > 145 && lum < 242 && sat < 0.25) gray[i] = 1;
    if ((r - g > 20 && r - b > 20) || (g - r > 20 && g - b > 20)) barrier[i] = 1;
  }

  const barrierDilated = dilate(barrier, width, height);
  const grayGuarded = new Uint8Array(N);
  for (let i = 0; i < N; i++) grayGuarded[i] = gray[i] && !barrierDilated[i] ? 1 : 0;

  const passA = components(grayGuarded, width, height, 'fill');
  const passB = components(gray, width, height, 'plain');
  const candidates = dedupe(passA.concat(passB));

  candidates.sort((a, b) => {
    const countA = a.polygon.length / 2;
    const countB = b.polygon.length / 2;
    const ay = a.polygon.reduce((sum, value, index) => index % 2 ? sum + value : sum, 0) / countA;
    const by = b.polygon.reduce((sum, value, index) => index % 2 ? sum + value : sum, 0) / countB;
    if (Math.abs(ay - by) > 8) return ay - by;
    const ax = a.polygon.reduce((sum, value, index) => index % 2 ? sum : sum + value, 0) / countA;
    const bx = b.polygon.reduce((sum, value, index) => index % 2 ? sum : sum + value, 0) / countB;
    return ax - bx;
  });

  self.postMessage({
    candidates: candidates.slice(0, 260),
    ms: Math.round(performance.now() - started),
    total: candidates.length
  });
};

function dilate(mask, width, height) {
  const out = new Uint8Array(mask.length);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      if (!mask[y * width + x]) continue;
      for (let dy = -1; dy <= 1; dy++) {
        const yy = y + dy;
        if (yy < 0 || yy >= height) continue;
        for (let dx = -1; dx <= 1; dx++) {
          const xx = x + dx;
          if (xx >= 0 && xx < width) out[yy * width + xx] = 1;
        }
      }
    }
  }
  return out;
}

function components(mask, width, height, source) {
  const seen = new Uint8Array(mask.length);
  const stack = new Int32Array(mask.length);
  const result = [];
  const minArea = Math.max(420, 0.0011 * width * height);
  const maxArea = 0.08 * width * height;
  const epsilon = Math.max(2.6, Math.min(width, height) * 0.0055);

  for (let seed = 0; seed < mask.length; seed++) {
    if (!mask[seed] || seen[seed]) continue;

    let top = 0;
    stack[top++] = seed;
    seen[seed] = 1;

    const points = [];
    let minX = Infinity;
    let minY = Infinity;
    let maxX = -Infinity;
    let maxY = -Infinity;
    let area = 0;
    let touchesBorder = false;
    let guard = 0;

    while (top) {
      const index = stack[--top];
      const x = index % width;
      const y = (index / width) | 0;
      area++;
      if (x < minX) minX = x;
      if (x > maxX) maxX = x;
      if (y < minY) minY = y;
      if (y > maxY) maxY = y;
      if (x <= 1 || y <= 1 || x >= width - 2 || y >= height - 2) touchesBorder = true;

      const left = x > 0 ? mask[index - 1] : 0;
      const right = x < width - 1 ? mask[index + 1] : 0;
      const up = y > 0 ? mask[index - width] : 0;
      const down = y < height - 1 ? mask[index + width] : 0;
      if (!left || !right || !up || !down) points.push(x, y);

      if (++guard > 220000) { touchesBorder = true; break; }

      const x0 = Math.max(0, x - 1);
      const x1 = Math.min(width - 1, x + 1);
      const y0 = Math.max(0, y - 1);
      const y1 = Math.min(height - 1, y + 1);
      for (let yy = y0; yy <= y1; yy++) {
        const row = yy * width;
        for (let xx = x0; xx <= x1; xx++) {
          const next = row + xx;
          if (mask[next] && !seen[next]) {
            seen[next] = 1;
            stack[top++] = next;
          }
        }
      }
    }

    if (touchesBorder) continue;
    const bw = maxX - minX + 1;
    const bh = maxY - minY + 1;
    if (bw < 16 || bh < 10) continue;
    if (area < minArea || area > maxArea) continue;
    if (area / (bw * bh) < 0.42) continue;
    if (bw / bh > 18 || bh / bw > 18) continue;

    const hull = convexHull(points);
    if (hull.length < 3) continue;
    const polygon = simplifyClosed(hull, epsilon);
    if (polygon.length < 3 || polygon.length > 12) continue;

    const polygonArea = Math.abs(areaOf(polygon));
    if (polygonArea < minArea * 0.75 || polygonArea > maxArea * 1.2) continue;
    if (polygonArea / (bw * bh) < 0.35) continue;

    result.push({
      polygon: polygon.flatMap((point) => [point[0], point[1]]),
      area: polygonArea,
      source,
      bbox: { x: minX, y: minY, w: bw, h: bh }
    });
  }
  return result;
}

function convexHull(flat) {
  const points = [];
  for (let i = 0; i < flat.length; i += 2) points.push([flat[i], flat[i + 1]]);
  points.sort((a, b) => a[0] - b[0] || a[1] - b[1]);

  const cross = (o, a, b) => (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
  const lower = [];
  for (const point of points) {
    while (lower.length >= 2 && cross(lower[lower.length - 2], lower[lower.length - 1], point) <= 0) lower.pop();
    lower.push(point);
  }
  const upper = [];
  for (let i = points.length - 1; i >= 0; i--) {
    const point = points[i];
    while (upper.length >= 2 && cross(upper[upper.length - 2], upper[upper.length - 1], point) <= 0) upper.pop();
    upper.push(point);
  }
  lower.pop();
  upper.pop();
  return lower.concat(upper);
}

function simplifyClosed(polygon, epsilon) {
  if (polygon.length <= 4) return polygon;
  let cx = 0;
  let cy = 0;
  for (const point of polygon) { cx += point[0]; cy += point[1]; }
  cx /= polygon.length;
  cy /= polygon.length;

  let start = 0;
  let best = -1;
  for (let i = 0; i < polygon.length; i++) {
    const dx = polygon[i][0] - cx;
    const dy = polygon[i][1] - cy;
    const dist = dx * dx + dy * dy;
    if (dist > best) { best = dist; start = i; }
  }
  const ring = polygon.slice(start).concat(polygon.slice(0, start), [polygon[start]]);
  const simplified = rdp(ring, epsilon);
  simplified.pop();
  return simplified;
}

function rdp(points, epsilon) {
  if (points.length < 3) return points;
  const first = points[0];
  const last = points[points.length - 1];
  let maxDist = 0;
  let index = 0;
  for (let i = 1; i < points.length - 1; i++) {
    const dist = perpendicular(points[i], first, last);
    if (dist > maxDist) { maxDist = dist; index = i; }
  }
  if (maxDist > epsilon) {
    const left = rdp(points.slice(0, index + 1), epsilon);
    const right = rdp(points.slice(index), epsilon);
    return left.slice(0, -1).concat(right);
  }
  return [first, last];
}

function perpendicular(point, a, b) {
  const dx = b[0] - a[0];
  const dy = b[1] - a[1];
  const length = Math.hypot(dx, dy) || 1;
  return Math.abs((point[0] - a[0]) * dy - (point[1] - a[1]) * dx) / length;
}

function areaOf(points) {
  let area = 0;
  for (let i = 0, n = points.length; i < n; i++) {
    const p = points[i];
    const q = points[(i + 1) % n];
    area += p[0] * q[1] - q[0] * p[1];
  }
  return area / 2;
}

function bboxIoU(a, b) {
  const x1 = Math.max(a.x, b.x);
  const y1 = Math.max(a.y, b.y);
  const x2 = Math.min(a.x + a.w, b.x + b.w);
  const y2 = Math.min(a.y + a.h, b.y + b.h);
  const inter = Math.max(0, x2 - x1) * Math.max(0, y2 - y1);
  if (!inter) return 0;
  return inter / (a.w * a.h + b.w * b.h - inter);
}

function dedupe(candidates) {
  const kept = [];
  for (const candidate of candidates) {
    let duplicate = false;
    for (const other of kept) {
      const iou = bboxIoU(candidate.bbox, other.bbox);
      if (iou > 0.55) { duplicate = true; break; }
      const inside = candidate.bbox.x >= other.bbox.x - 1 &&
        candidate.bbox.y >= other.bbox.y - 1 &&
        candidate.bbox.x + candidate.bbox.w <= other.bbox.x + other.bbox.w + 1 &&
        candidate.bbox.y + candidate.bbox.h <= other.bbox.y + other.bbox.h + 1;
      if (inside && candidate.area < other.area * 0.55) { duplicate = true; break; }
    }
    if (!duplicate) kept.push(candidate);
  }
  return kept;
}
