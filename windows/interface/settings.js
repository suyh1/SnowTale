"use strict";
const $ = (selector) => document.querySelector(selector);
const host = window.chrome?.webview;
const main = $("#main"),
  nav = $("#nav"),
  overlay = $("#overlay"),
  surface = $("#surface");
const names = ["主题", "天气", "伙伴", "清扫", "巡游", "音乐", "通用"];
const glyphs = {
  calendar: "M4 6h16v14H4zM8 3v5m8-5v5M4 10h16",
  arrow: "M5 12h14m-6-6 6 6-6 6",
  up: "M6 18 18 6M7 6h11v11",
  snow: "M12 2v20M3.5 7l17 10M3.5 17l17-10M9 4l3 3 3-3m-6 16 3-3 3 3",
  tune: "M3 7h9m4 0h5M3 17h3m4 0h11M12 4v6M7 14v6",
  music: "M9 17V6l10-2v11M9 17a3 2 0 1 1-3-2m13 0a3 2 0 1 1-3-2",
  grid: "M3 3h8v10H3zM14 3h7v6h-7zM14 12h7v9h-7zM3 16h8v5H3z",
};
function icon(k) {
  return (
    '<svg class="ico" aria-hidden="true" viewBox="0 0 24 24"><path d="' +
    glyphs[k] +
    '"/></svg>'
  );
}
function el(tag, cls, text) {
  const n = document.createElement(tag);
  if (cls) n.className = cls;
  if (text !== undefined) n.textContent = text;
  return n;
}
function button(label, cls, fn) {
  const b = el("button", cls, label);
  b.type = "button";
  b.onclick = fn;
  return b;
}
function iconEnd(b, k) {
  b.insertAdjacentHTML("beforeend", " " + icon(k));
  return b;
}
let state,
  page = 0,
  filter = null,
  modal = "",
  source = null,
  origin = null,
  cleanup = null,
  closing = false,
  transition = 0,
  pausedTicker = false;
let artObserver = null;
const artCache = new Map(),
  requested = new Set();
function send(s) {
  host?.postMessage(s);
}
function apply(id) {
  if (Number.isInteger(id)) send("set:" + state.rev + ":" + id);
}
function themeGroups() {
  const [automatic, festivals, terms, christmas] = state.pages[0].items;
  return {
    automatic,
    groups: [
      { name: "节日", items: festivals.items },
      ...terms.items.map((x) => ({ name: x.name.slice(0, 1), items: x.items })),
      { name: "圣诞", items: [christmas] },
    ],
  };
}
function activeTheme() {
  return state.catalog[state.theme];
}
function themeId(option) {
  return state.catalog.findIndex((t) => t[0] === option.name);
}
function currentEntry() {
  return themeGroups()
    .groups.flatMap((g) => g.items)
    .find((o) => themeId(o) === state.theme);
}
function groupIndex() {
  const i = themeGroups().groups.findIndex((g) =>
    g.items.some((o) => themeId(o) === state.theme),
  );
  return Math.max(0, i);
}
function go(n) {
  if (!state.pages[n]?.name) return;
  page = n;
  filter = null;
  window.scrollTo(0, 0);
  render(true);
}
function segment(label, items, selected, onChoose) {
  const box = el("div", "segment");
  box.setAttribute("role", "group");
  box.setAttribute("aria-label", label);
  items.forEach((name, i) => {
    const b = button(name, "", () => onChoose(i));
    b.setAttribute("aria-pressed", String(i === selected));
    box.append(b);
  });
  box.onkeydown = (e) => {
    const keys = ["ArrowLeft", "ArrowRight", "Home", "End"];
    if (!keys.includes(e.key)) return;
    const bs = [...box.children],
      i = bs.indexOf(document.activeElement);
    e.preventDefault();
    bs[
      e.key === "Home"
        ? 0
        : e.key === "End"
          ? bs.length - 1
          : (i + (e.key === "ArrowLeft" ? -1 : 1) + bs.length) % bs.length
    ].focus();
  };
  return box;
}
function fillArt(node, id) {
  const data = artCache.get(id);
  if (!data) {
    node.classList.remove("skeleton");
    node.classList.add("failed");
    node.textContent = "暂无预览";
    return;
  }
  const img = new Image();
  img.alt = "";
  img.className = node.classList.contains("modalart") ? "modalart" : "art";
  img.src = data;
  img
    .decode()
    .then(() => {
      if (node.isConnected) node.replaceWith(img);
    })
    .catch(() => {
      node.classList.remove("skeleton");
      node.textContent = "预览暂不可用";
    });
}
function art(id) {
  const box = el("span", "art skeleton");
  box.dataset.art = id;
  box.setAttribute("aria-label", "正在加载场景预览");
  if (artCache.has(id)) queueMicrotask(() => fillArt(box, id));
  else artObserver.observe(box);
  return box;
}
function observeArts() {
  artObserver?.disconnect();
  artObserver = new IntersectionObserver(
    (entries) => {
      for (const e of entries)
        if (e.isIntersecting) {
          artObserver.unobserve(e.target);
          const id = Number(e.target.dataset.art);
          if (artCache.has(id)) fillArt(e.target, id);
          else if (!requested.has(id)) {
            requested.add(id);
            send("art:" + id);
          }
        }
    },
    { rootMargin: "80px" },
  );
}
function card(option) {
  const id = themeId(option),
    b = button("", "tile tilt", () => detail(option, b));
  b.dataset.theme = id;
  b.setAttribute("aria-label", "查看" + option.name);
  b.setAttribute("aria-haspopup", "dialog");
  if (id === state.theme) b.setAttribute("aria-current", "true");
  const footer = el("span", "cardfoot");
  footer.append(
    el("strong", "", option.name),
    el("span", "mark", id === state.theme ? "使用中" : "↗"),
  );
  b.append(art(id), footer);
  b.insertAdjacentHTML("beforeend", '<i class="edge"></i><i class="glow"></i>');
  return b;
}
function chartOptions() {
  return state.pages[1].items[0].items
    .map((o) => ({ ...o, number: Number(o.name.match(/-?\d+/)?.[0]) }))
    .filter((o) => Number.isFinite(o.number))
    .sort((a, b) => a.number - b.number);
}
function miniChart() {
  const options = chartOptions(),
    current = options.find((o) => o.on) || options[0];
  const panel = button("", "panel weather-short", () => go(1));
  const line = el("div", "line");
  line.append(
    el("h3", "", state.pages[1].items[0].name),
    el("span", "", "调节 ↗"),
  );
  const value = el("div", "value"),
    label = el("div");
  label.append(el("strong", "", current.number), el("small", "", "片"));
  const points = options
    .map(
      (o, i) =>
        5 +
        (i * 94) / (options.length - 1) +
        "," +
        (29 - (24 * o.number) / options.at(-1).number),
    )
    .join(" ");
  value.append(label);
  value.insertAdjacentHTML(
    "beforeend",
    '<svg aria-hidden="true" class="spark" viewBox="0 0 104 34"><polyline points="' +
      points +
      '"/></svg>',
  );
  panel.append(line, value);
  return panel;
}
function themePage() {
  const { automatic, groups } = themeGroups(),
    t = activeTheme(),
    bento = el("div", "bento");
  const hero = button("", "hero tilt", () =>
    detail(currentEntry(), hero, true),
  );
  hero.setAttribute("aria-haspopup", "dialog");
  hero.dataset.theme = state.theme;
  hero.innerHTML =
    '<i class="glow"></i><i class="edge"></i><i class="aurora"></i><small>当前桌面</small>';
  hero.append(
    el("strong", "", t[0]),
    el("span", "hero-sub", t[2]),
    iconEnd(el("span", "cta", "查看场景"), "up"),
  );
  const side = el("div", "side"),
    mode = el("section", "panel mode");
  const line = el("div", "line");
  line.append(el("h3", "", "主题模式"));
  line.insertAdjacentHTML("beforeend", icon("calendar"));
  mode.append(
    line,
    segment("主题模式", ["跟随日期", "手动选择"], automatic.on ? 0 : 1, (i) => {
      if (i === 0) {
        if (!automatic.on) apply(automatic.id);
      } else if (automatic.on) apply(currentEntry().id);
      else library(document.activeElement);
    }),
  );
  side.append(mode, miniChart());
  bento.append(hero, side);
  main.append(bento);
  const ticker = el("div", "ticker"),
    wrap = el("div", "marquee"),
    belt = el("div", "belt");
  if (pausedTicker) ticker.classList.add("stopped");
  for (let copy = 0; copy < 2; copy++) {
    const items = el("div");
    if (copy) items.setAttribute("aria-hidden", "true");
    for (const o of groups[0].items) {
      const b = button(o.name, "", () => detail(o, b));
      if (copy) b.tabIndex = -1;
      items.append(b);
    }
    belt.append(items);
  }
  const pause = button(pausedTicker ? "▶" : "Ⅱ", "ticker-pause", () => {
    pausedTicker = !pausedTicker;
    ticker.classList.toggle("stopped", pausedTicker);
    pause.textContent = pausedTicker ? "▶" : "Ⅱ";
    pause.setAttribute("aria-label", pausedTicker ? "继续滚动" : "暂停滚动");
  });
  pause.setAttribute("aria-label", pausedTicker ? "继续滚动" : "暂停滚动");
  wrap.append(belt);
  ticker.append(el("span", "", "节日漫游"), wrap, pause);
  main.append(ticker);
  const head = el("div", "sectionhead"),
    all = button("全部主题", "secondary", () => library(all));
  iconEnd(all, "grid");
  head.append(el("h2", "", "主题图鉴"), all);
  main.append(head);
  if (filter === null) filter = groupIndex();
  const filters = el("div", "filters");
  const tiles = el("div", "tiles");
  function tilesFor(i) {
    filter = i;
    tiles.replaceChildren(...groups[i].items.map(card));
    Motion.entrance(tiles.children);
    filters
      .querySelectorAll("button")
      .forEach((b, j) => b.setAttribute("aria-pressed", String(i === j)));
  }
  filters.append(
    segment(
      "主题分类",
      groups.map((g) => g.name),
      filter,
      tilesFor,
    ),
  );
  tiles.replaceChildren(...groups[filter].items.map(card));
  main.append(filters, tiles);
}
function makeCounter(value) {
  const root = el("span", "counter"),
    wheels = [];
  root.setAttribute("role", "img");
  const width = Math.max(3, String(chartOptions().at(-1).number).length);
  for (let i = 0; i < width; i++) {
    const wheel = el("span", "digit");
    for (let d = 0; d <= 10; d++) wheel.append(el("span", "", d % 10));
    root.append(wheel);
    wheels.push(wheel);
  }
  let shown = value;
  function paint(n) {
    wheels.forEach((wheel, i) => {
      const place = 10 ** (width - i - 1),
        digit = Math.floor(n / place) % 10;
      const carry = Math.max(0, (n % place) - (place - 1));
      wheel.style.visibility =
        n < place && i < width - 1 ? "hidden" : "visible";
      wheel.style.transform = "translateY(-" + (digit + carry) * 1.1 + "em)";
    });
    root.setAttribute("aria-label", String(Math.round(n)));
  }
  paint(value);
  return {
    root,
    set(n) {
      Motion.spring(
        root,
        shown,
        n,
        (v) => {
          shown = v;
          paint(v);
        },
        { k: 250, d: 30 },
      );
    },
  };
}
function fullChart(control, previousCount) {
  const options = chartOptions(),
    last = options.length - 1;
  let saved = options.findIndex((o) => o.on);
  if (saved < 0) saved = 0;
  let active = saved,
    grab = null;
  const box = el("section", "panel chart"),
    head = el("div", "line");
  head.append(
    el("h3", "", control.name),
    el("span", "minor", "滑动或使用方向键选择"),
  );
  const quantity = options[active].number;
  const count = makeCounter(previousCount ?? quantity),
    v = el("div", "chart-value");
  if (previousCount != null && previousCount !== quantity) count.set(quantity);
  v.append(count.root, el("small", "", "片"));
  const plot = el("div", "plot");
  plot.tabIndex = 0;
  plot.setAttribute("role", "slider");
  plot.setAttribute("aria-label", control.name);
  plot.setAttribute("aria-valuemin", options[0].number);
  plot.setAttribute("aria-valuemax", options[last].number);
  // Equal horizontal spacing represents the available presets, height their actual quantities.
  const x = (i) => 18 + (964 * i) / last,
    y = (i) => 106 - (90 * options[i].number) / options[last].number;
  const line = options.map((_, i) => x(i) + "," + y(i)).join(" ");
  const points = options
    .map(
      (_, i) =>
        '<circle cx="' +
        x(i) +
        '" cy="' +
        y(i) +
        '" r="3.5" fill="white" stroke="#248369" stroke-width="1.5"/>',
    )
    .join("");
  plot.innerHTML =
    '<svg viewBox="0 0 1000 125" preserveAspectRatio="none" aria-hidden="true"><path d="M18 25H982M18 65H982M18 105H982" stroke="#dce6de" stroke-dasharray="4 5"/><polygon points="18,115 ' +
    line +
    ' 982,115" fill="#dbefe5"/><polyline points="' +
    line +
    '" fill="none" stroke="#248369" stroke-width="2.5" vector-effect="non-scaling-stroke"/>' +
    points +
    '<line class="cursor" y1="5" y2="115" stroke="#317d70" stroke-dasharray="4 3"/></svg>';
  const dot = el("i");
  dot.style.cssText =
    "position:absolute;width:12px;height:12px;border-radius:50%;background:#126653;border:2px solid white;box-shadow:0 0 0 1px #126653;transform:translate(-50%,-50%);pointer-events:none";
  plot.append(dot);
  const axis = el("div", "axis");
  options.forEach((o, i) => {
    const label = el("span", "", o.number);
    label.style.left = x(i) / 10 + "%";
    axis.append(label);
  });
  function select(i) {
    const changed = active !== i;
    active = i;
    const n = options[i].number;
    if (changed) count.set(n);
    plot.setAttribute("aria-valuenow", n);
    plot.setAttribute("aria-valuetext", n + " 片");
    dot.style.left = x(i) / 10 + "%";
    dot.style.top = y(i) / 1.25 + "%";
    const c = plot.querySelector(".cursor");
    c.setAttribute("x1", x(i));
    c.setAttribute("x2", x(i));
  }
  function track(e) {
    const r = plot.getBoundingClientRect();
    const i = Math.round(
      ((((e.clientX - r.left) / r.width) * 1000 - 18) * last) / 964,
    );
    select(Math.max(0, Math.min(last, i)));
  }
  function commit() {
    if (active !== saved) {
      saved = active;
      apply(options[active].id);
    }
  }
  plot.onpointerdown = (e) => {
    if (e.button !== 0 || !e.isPrimary) return;
    grab = e.pointerId;
    plot.setPointerCapture(grab);
    track(e);
  };
  plot.onpointermove = (e) => {
    if (e.pointerId === grab) track(e);
  };
  plot.onpointerup = (e) => {
    if (e.pointerId === grab) {
      grab = null;
      track(e);
      commit();
    }
  };
  plot.onpointercancel = () => {
    grab = null;
    select(saved);
  };
  plot.onkeydown = (e) => {
    const move = {
      ArrowLeft: active - 1,
      ArrowDown: active - 1,
      ArrowRight: active + 1,
      ArrowUp: active + 1,
      Home: 0,
      End: last,
    };
    if (e.key in move) {
      e.preventDefault();
      select(Math.max(0, Math.min(last, move[e.key])));
      commit();
    }
  };
  select(active);
  box.append(head, v, plot, axis);
  return box;
}
function settingsPage(previousCount) {
  const grid = el("div", "settings-grid");
  state.pages[page].items.forEach((c, i) => {
    if (page === 1 && i === 0) {
      grid.append(fullChart(c, previousCount));
      return;
    }
    if (c.type === 1) {
      const row = el("section", "setting");
      row.append(
        el("h3", "", c.name),
        segment(
          c.name,
          c.items.map((o) => o.name),
          c.items.findIndex((o) => o.on),
          (j) => apply(c.items[j].id),
        ),
      );
      grid.append(row);
    } else if (c.type === 2) {
      const row = button("", "setting check", () => apply(c.id));
      row.setAttribute("role", "switch");
      row.setAttribute("aria-checked", String(!!c.on));
      row.disabled = !!c.disabled;
      row.append(el("h3", "", c.name), el("span", "switch"));
      grid.append(row);
    } else {
      const row = button("", "setting action", () => apply(c.id));
      row.disabled = !!c.disabled;
      row.append(el("h3", "", c.name));
      iconEnd(row, "arrow");
      grid.append(row);
    }
  });
  main.append(grid);
}
function render(enter = false) {
  // A native save acknowledgement can arrive while the odometer is still rolling.
  const reading = !enter && main.querySelector(".counter");
  const previousCount = reading
    ? Number(reading.getAttribute("aria-label"))
    : null;
  const focus = document.activeElement;
  const inMain = main.contains(focus);
  const inNav = nav.contains(focus);
  const label = focus?.textContent,
    role = focus?.getAttribute("aria-label");
  const x = window.scrollX,
    y = window.scrollY;
  if (!state.pages[page].name) page = 0;
  document.documentElement.classList.toggle(
    "quiet",
    state.pages[6].items.some((x) => x.name === "省电模式" && x.on),
  );
  nav.replaceChildren();
  state.pages.forEach((p, i) => {
    if (!p.name) return;
    const b = button(names[i], "", () => go(i));
    b.setAttribute("aria-label", p.name);
    if (i === page) b.setAttribute("aria-current", "page");
    nav.append(b);
  });
  observeArts();
  main.replaceChildren();
  main.setAttribute("aria-busy", "false");
  const head = el("div", "pagehead");
  head.append(
    el("h1", "", state.pages[page].name),
    el(
      "time",
      "date",
      new Intl.DateTimeFormat("zh-CN", {
        month: "long",
        day: "numeric",
        weekday: "long",
      }).format(new Date()),
    ),
  );
  main.append(head);
  if (page === 0) themePage();
  else settingsPage(previousCount);
  if (enter)
    Motion.entrance(main.querySelectorAll(".bento,.setting,.chart,.tile"));
  if (inNav)
    nav.querySelector("[aria-current]")?.focus({ preventScroll: true });
  else if (inMain && !modal) {
    const target = [...main.querySelectorAll("button,[role=slider]")].find(
      (b) =>
        role ? b.getAttribute("aria-label") === role : b.textContent === label,
    );
    target?.focus({ preventScroll: true });
  }
  if (!enter) window.scrollTo(x, y);
}
function begin(type, trigger) {
  const bounds = trigger?.getBoundingClientRect();
  if (bounds)
    bounds.radius = Math.min(
      parseFloat(getComputedStyle(trigger).borderTopLeftRadius) || 0,
      bounds.height / 2,
    );
  if (modal) closeModal(true);
  modal = type;
  source = trigger;
  origin = bounds;
  closing = false;
  transition++;
  overlay.className = type === "sheet" ? "sheet" : "";
  surface.style.cssText = "";
  surface.replaceChildren();
  overlay.setAttribute("aria-labelledby", "dialog-title");
  document.body.classList.add("modal");
  overlay.showModal();
}
function closeModal(now = false) {
  if (!modal || (closing && !now)) return;
  closing = true;
  const n = ++transition;
  const finish = () => {
    if (n !== transition) return;
    Motion.stop(surface);
    cleanup?.();
    cleanup = null;
    overlay.close();
    modal = "";
    closing = false;
    document.body.classList.remove("modal");
    surface.replaceChildren();
    surface.style.cssText = "";
    if (source?.isConnected) source.focus({ preventScroll: true });
    else nav.querySelector("[aria-current]")?.focus({ preventScroll: true });
  };
  if (now || Motion.quiet()) finish();
  else if (modal === "sheet") {
    const a = surface.animate([{ translate: "0 0" }, { translate: "0 102%" }], {
      duration: 180,
      easing: "ease-in",
    });
    a.onfinish = finish;
  } else Motion.morph(surface, origin, true, finish);
}
function closeButton() {
  const b = button("×", "dialog-close", () => closeModal());
  b.setAttribute("aria-label", "关闭");
  return b;
}
function detail(option, trigger, hero = false) {
  if (!option) return;
  const id = themeId(option),
    t = state.catalog[id];
  begin("detail", trigger);
  const image = hero ? el("img", "modalart") : art(id);
  if (hero) {
    image.src = "aurora.jpg";
    image.alt = "";
  } else image.classList.add("modalart");
  const pad = el("div", "modalpad"),
    h = el("h2", "", t[0]);
  h.id = "dialog-title";
  pad.append(h, el("p", "", t[1] + " · " + t[2]));
  const b = button(
    id === state.theme ? "正在使用" : "应用这个主题",
    "primary",
    () => {
      apply(option.id);
      closeModal();
    },
  );
  b.disabled = id === state.theme;
  pad.append(b);
  surface.append(image, pad, closeButton());
  Motion.morph(surface, origin, false);
  surface.querySelector(".dialog-close").focus({ preventScroll: true });
}
function quick() {
  const trigger = $("#quick");
  begin("quick", trigger);
  const pad = el("div", "modalpad"),
    h = el("h2", "", "快捷操作");
  h.id = "dialog-title";
  const list = el("div", "quick-list");
  const choices = [
    state.pages[6].items[0],
    state.pages[1].items.at(-1),
    state.pages[4].items.at(-1),
    state.pages[5].items.find((o) => o.name.startsWith("显示")),
  ];
  for (const c of choices.filter(Boolean))
    list.append(
      button(c.name, "", () => {
        apply(c.id);
        closeModal();
      }),
    );
  pad.append(h, list);
  surface.append(pad, closeButton());
  Motion.morph(surface, origin, false);
  list.firstChild?.focus({ preventScroll: true });
}
function library(trigger) {
  begin("sheet", trigger);
  const handle = button("", "handle", () => {});
  handle.setAttribute("aria-label", "调整抽屉高度，可拖动或按上下方向键");
  const body = el("div", "sheet-body"),
    h = el("h2", "", "全部主题");
  h.id = "dialog-title";
  body.append(h);
  const { groups } = themeGroups();
  groups.forEach((g) => {
    const head = el("h3", "sectionhead", g.name),
      tiles = el("div", "tiles");
    tiles.append(...g.items.map(card));
    body.append(head, tiles);
  });
  surface.append(handle, body, closeButton());
  cleanup = Motion.drawer(overlay, surface, handle, () => closeModal());
  handle.focus({ preventScroll: true });
}
overlay.addEventListener("cancel", (e) => {
  e.preventDefault();
  closeModal();
});
let backdropPress = false;
overlay.addEventListener("pointerdown", (e) => {
  backdropPress = e.target === overlay;
});
overlay.addEventListener("click", (e) => {
  if (backdropPress && e.target === overlay) closeModal();
  backdropPress = false;
});
document.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && !modal) {
    e.preventDefault();
    send("close");
  }
});
$("#quick").innerHTML = icon("tune") + " 快捷操作";
$("#quick").onclick = () => {
  if (state) quick();
};
host?.addEventListener("message", (e) => {
  const m = e.data;
  if (m.kind === "art") {
    const data = m.data ? "data:image/png;base64," + m.data : "";
    artCache.set(m.id, data);
    requested.delete(m.id);
    document
      .querySelectorAll('[data-art="' + m.id + '"]')
      .forEach((n) => fillArt(n, m.id));
  } else if (m.kind === "state") {
    const initial = !state;
    if (modal && !closing) closeModal(true);
    state = m;
    render(initial);
  }
});
send("ready");
