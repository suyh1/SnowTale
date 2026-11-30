"use strict";
const Motion = (() => {
  const preference = matchMedia("(prefers-reduced-motion: reduce)");
  const quiet = () =>
    preference.matches || document.documentElement.classList.contains("quiet");
  const running = new WeakMap();
  function stop(el) {
    running.get(el)?.();
    running.delete(el);
  }
  // Integrate in short substeps so a missed frame cannot destabilize the spring.
  function spring(el, from, to, paint, options = {}) {
    stop(el);
    if (quiet()) {
      paint(to);
      options.end?.();
      return;
    }
    let x = from,
      velocity = options.velocity || 0,
      last = performance.now(),
      frame = 0;
    const cancel = () => cancelAnimationFrame(frame);
    running.set(el, cancel);
    function step(now) {
      if (!el.isConnected) {
        stop(el);
        return;
      }
      let dt = Math.min(0.045, (now - last) / 1000);
      last = now;
      while (dt > 0) {
        const h = Math.min(0.008, dt);
        velocity +=
          ((to - x) * (options.k || 270) - velocity * (options.d || 29)) * h;
        x += velocity * h;
        dt -= h;
      }
      if (
        quiet() ||
        (Math.abs(to - x) < 0.0008 && Math.abs(velocity) < 0.012)
      ) {
        paint(to);
        running.delete(el);
        options.end?.();
        return;
      }
      paint(x);
      frame = requestAnimationFrame(step);
    }
    paint(x);
    frame = requestAnimationFrame(step);
  }
  function entrance(elements) {
    if (quiet()) return;
    Array.from(elements).forEach((el, i) =>
      el.animate(entranceFrames, {
        duration: 460,
        delay: Math.min(i, 12) * 24,
        easing: "linear",
        fill: "backwards",
      }),
    );
  }
  const entranceFrames = Array.from({ length: 31 }, (_, i) => {
    const t = (i / 30) * 0.46;
    const displacement =
      i === 30
        ? 0
        : Math.exp(-13 * t) * (Math.cos(12 * t) + (13 / 12) * Math.sin(12 * t));
    return {
      translate: "0 " + 12 * displacement + "px",
      opacity: Math.min(1, t / 0.18),
    };
  });
  const morphProgress = new WeakMap();
  // FLIP both the bounds and the corner radius from the original card or capsule.
  function morph(el, origin, reverse, done) {
    if (!origin?.width || quiet()) {
      done?.();
      return;
    }
    el.style.transformOrigin = "0 0";
    el.style.transform = "";
    const dest = el.getBoundingClientRect();
    const sx = origin.width / dest.width,
      sy = origin.height / dest.height;
    spring(
      el,
      reverse ? (morphProgress.get(el) ?? 1) : 0,
      reverse ? 0 : 1,
      (t) => {
        morphProgress.set(el, t);
        const u = 1 - t;
        el.style.transform =
          "translate(" +
          (origin.left - dest.left) * u +
          "px," +
          (origin.top - dest.top) * u +
          "px) scale(" +
          (1 + (sx - 1) * u) +
          "," +
          (1 + (sy - 1) * u) +
          ")";
        const radius = 22 * t + (origin.radius ?? 16) * u;
        el.style.borderRadius =
          radius / (1 + (sx - 1) * u) +
          "px / " +
          radius / (1 + (sy - 1) * u) +
          "px";
      },
      {
        k: 420,
        d: 40,
        end: () => {
          morphProgress.delete(el);
          el.style.transform = "";
          el.style.borderRadius = "";
          done?.();
        },
      },
    );
  }
  let tilt = null,
    rx = 0,
    ry = 0;
  function release() {
    if (!tilt) return;
    const el = tilt,
      x = rx,
      y = ry;
    tilt = null;
    spring(
      el,
      1,
      0,
      (v) => {
        el.style.setProperty("--rx", x * v + "deg");
        el.style.setProperty("--ry", y * v + "deg");
        el.style.setProperty("--shine", String(v));
      },
      { k: 260, d: 21 },
    );
  }
  function follow(e) {
    const el = e.target.closest?.(".tilt");
    if (el !== tilt) release();
    if (!el || quiet() || (e.pointerType === "touch" && !e.buttons)) return;
    stop(el);
    tilt = el;
    const b = el.getBoundingClientRect();
    const x = Math.max(0, Math.min(1, (e.clientX - b.left) / b.width)),
      y = Math.max(0, Math.min(1, (e.clientY - b.top) / b.height));
    rx = (0.5 - y) * 8;
    ry = (x - 0.5) * 10;
    el.style.setProperty("--rx", rx + "deg");
    el.style.setProperty("--ry", ry + "deg");
    el.style.setProperty("--mx", Math.round(x * 100) + "%");
    el.style.setProperty("--my", Math.round(y * 100) + "%");
    el.style.setProperty("--shine", "1");
  }
  document.addEventListener("pointermove", follow);
  document.addEventListener("pointerdown", follow);
  for (const event of ["pointerup", "pointercancel"])
    document.addEventListener(event, release);
  document.addEventListener("pointerout", (e) => {
    if (tilt && !tilt.contains(e.relatedTarget)) release();
  });
  window.addEventListener("blur", release);
  function drawer(dialog, surface, handle, close) {
    let start = 0,
      base = 0,
      velocity = 0,
      last = 0,
      time = 0,
      pointer = null,
      height = 0;
    const anchors = () => [
      Math.min(210, innerHeight * 0.35),
      innerHeight * 0.6,
      innerHeight * 0.87,
    ];
    const paint = (h) => {
      height = h;
      surface.style.height = h + "px";
    };
    const snap = (h, v = 0) =>
      spring(surface, height, h, paint, { k: 300, d: 32, velocity: v });
    paint(anchors()[1]);
    if (!quiet())
      surface.animate([{ translate: "0 100%" }, { translate: "0 0" }], {
        duration: 260,
        easing: "cubic-bezier(.16,.85,.3,1)",
      });
    handle.onpointerdown = (e) => {
      if (!e.isPrimary || e.button !== 0) return;
      stop(surface);
      pointer = e.pointerId;
      start = last = e.clientY;
      base = height;
      time = performance.now();
      velocity = 0;
      handle.setPointerCapture(pointer);
    };
    handle.onpointermove = (e) => {
      if (e.pointerId !== pointer) return;
      const now = performance.now(),
        h = base + start - e.clientY,
        cap = anchors()[2],
        low = 72;
      velocity =
        0.55 * velocity +
        (0.45 * (last - e.clientY) * 1000) / Math.max(8, now - time);
      last = e.clientY;
      time = now;
      paint(
        h > cap
          ? cap + (h - cap) * 0.22
          : h < low
            ? Math.max(34, low + (h - low) * 0.22)
            : h,
      );
    };
    function finish(e, cancelled) {
      if (e.pointerId !== pointer) return;
      pointer = null;
      if (handle.hasPointerCapture(e.pointerId))
        handle.releasePointerCapture(e.pointerId);
      const v =
        cancelled || performance.now() - time > 110
          ? 0
          : Math.max(-1800, Math.min(1800, velocity));
      const projected = height + v * 0.16,
        points = anchors();
      if (!cancelled && projected < points[0] * 0.6) {
        close();
        return;
      }
      snap(
        points.reduce((a, b) =>
          Math.abs(b - projected) < Math.abs(a - projected) ? b : a,
        ),
        v,
      );
    }
    handle.onpointerup = (e) => finish(e, false);
    handle.onpointercancel = (e) => finish(e, true);
    handle.onkeydown = (e) => {
      const points = anchors();
      if (e.key === "ArrowUp" || e.key === "ArrowDown") {
        e.preventDefault();
        snap(
          e.key === "ArrowUp"
            ? (points.find((x) => x > height + 3) ?? points[2])
            : (points
                .slice()
                .reverse()
                .find((x) => x < height - 3) ?? points[0]),
        );
      }
    };
    const onResize = () => paint(Math.min(height, anchors()[2]));
    window.addEventListener("resize", onResize);
    return () => {
      window.removeEventListener("resize", onResize);
      stop(surface);
    };
  }
  // Sample a damped spring once. WAAPI can then play the press feedback on the compositor.
  const recoil = [];
  let compression = 0.96,
    speed = 0;
  for (let frame = 0; frame <= 30; frame++) {
    recoil.push({
      scale: String(compression),
      boxShadow:
        "inset 0 2px 5px rgba(19,36,31," +
        Math.min(0.15, Math.max(0, (1 - compression) * 3.5)) +
        ")",
    });
    speed += ((1 - compression) * 450 - speed * 23) / 90;
    compression += speed / 90;
  }
  recoil.push({ scale: "1", boxShadow: "inset 0 0 0 transparent" });
  function pressRelease(e) {
    const el = e.target.closest?.("button");
    if (!quiet() && el && !el.disabled)
      el.animate(recoil, { duration: 345, easing: "linear" });
  }
  document.addEventListener("pointerup", pressRelease);
  document.addEventListener("keyup", (e) => {
    if (e.key === " " || e.key === "Enter") pressRelease(e);
  });
  return { spring, stop, quiet, entrance, morph, drawer };
})();
