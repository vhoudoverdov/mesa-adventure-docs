"""Pure-Python SVG drawing primitives for mesa-adventure-docs diagrams & charts.

Zero external dependencies (stdlib only). Produces crisp, self-contained SVG files
with consistent Chronicle-parchment / ink styling that render identically in GitHub,
VS Code, and web browsers.
"""
from __future__ import annotations

from html import escape
from typing import Iterable, Sequence

# Chronicle-parchment palette matching mesa-adventure's in-game Chronicle & sim charts
PALETTE = {
    "bg": "#FAF6EE",
    "card": "#FFFDF8",
    "panel_pure": "#EEF6EE",
    "panel_pure_stroke": "#3D7A47",
    "panel_ursina": "#EEF2FA",
    "panel_ursina_stroke": "#3B5F9E",
    "panel_warn": "#FDF0EA",
    "panel_warn_stroke": "#B84A27",
    "panel_gold": "#FBF5E4",
    "panel_gold_stroke": "#A67C2E",
    "panel_purple": "#F4EEF9",
    "panel_purple_stroke": "#6D4491",
    "panel_teal": "#EAF6F5",
    "panel_teal_stroke": "#2C7D78",
    "panel_neutral": "#F3EFE8",
    "panel_neutral_stroke": "#8C7A64",
    "ink": "#2B2118",
    "ink_mid": "#5E4C3B",
    "ink_light": "#8A7763",
    "border": "#C9B99F",
    "grid": "#E6DDD0",
    "accent_green": "#2E7D32",
    "accent_red": "#B73A2C",
    "accent_blue": "#2B649E",
    "accent_amber": "#B56A1B",
    "accent_purple": "#733D9E",
    "accent_teal": "#257E78",
}

FONT_SANS = "'Segoe UI', -apple-system, BlinkMacSystemFont, Roboto, Helvetica, Arial, sans-serif"
FONT_MONO = "'Cascadia Code', Consolas, 'Courier New', monospace"


class SvgCanvas:
    """Minimal, composable SVG builder with arrow markers and diagram helpers."""

    def __init__(self, width: int, height: int, title: str = "", subtitle: str = "") -> None:
        self.width = width
        self.height = height
        self.title = title
        self.subtitle = subtitle
        self._defs: list[str] = []
        self._body: list[str] = []
        self._marker_colors: set[str] = set()

        # Default background + subtle outer border
        self._body.append(
            f'<rect x="0" y="0" width="{width}" height="{height}" fill="{PALETTE["bg"]}" rx="10" />'
        )
        self._body.append(
            f'<rect x="1" y="1" width="{width - 2}" height="{height - 2}" fill="none" '
            f'stroke="{PALETTE["border"]}" stroke-width="1.5" rx="10" />'
        )
        if title:
            self.text(28, 36, title, size=20, weight="700", fill=PALETTE["ink"])
        if subtitle:
            self.text(28, 56, subtitle, size=12, fill=PALETTE["ink_mid"])

    def _ensure_marker(self, color: str) -> str:
        safe = color.lstrip("#")
        mid = f"arrow-{safe}"
        if mid not in self._marker_colors:
            self._marker_colors.add(mid)
            self._defs.append(
                f'<marker id="{mid}" viewBox="0 0 10 10" refX="8.5" refY="5" '
                f'markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
                f'<path d="M 0 1.2 L 9.2 5 L 0 8.8 z" fill="{color}" />'
                f"</marker>"
            )
        return f"url(#{mid})"

    def raw(self, fragment: str) -> None:
        self._body.append(fragment)

    def rect(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        *,
        fill: str = PALETTE["card"],
        stroke: str = PALETTE["border"],
        stroke_width: float = 1.4,
        rx: float = 8,
        dash: str = "",
        opacity: float = 1.0,
    ) -> None:
        attrs = [
            f'x="{x:.1f}"',
            f'y="{y:.1f}"',
            f'width="{w:.1f}"',
            f'height="{h:.1f}"',
            f'fill="{fill}"',
            f'stroke="{stroke}"',
            f'stroke-width="{stroke_width}"',
            f'rx="{rx}"',
        ]
        if dash:
            attrs.append(f'stroke-dasharray="{dash}"')
        if opacity < 1.0:
            attrs.append(f'fill-opacity="{opacity:.2f}"')
        self._body.append(f"<rect {' '.join(attrs)} />")

    def circle(
        self,
        cx: float,
        cy: float,
        r: float,
        *,
        fill: str = PALETTE["ink"],
        stroke: str = "none",
        stroke_width: float = 1.5,
    ) -> None:
        self._body.append(
            f'<circle cx="{cx:.1f}" cy="{cy:.1f}" r="{r:.1f}" '
            f'fill="{fill}" stroke="{stroke}" stroke-width="{stroke_width}" />'
        )

    def line(
        self,
        x1: float,
        y1: float,
        x2: float,
        y2: float,
        *,
        stroke: str = PALETTE["ink_mid"],
        stroke_width: float = 1.6,
        dash: str = "",
        arrow_end: bool = False,
        arrow_start: bool = False,
    ) -> None:
        attrs = [
            f'x1="{x1:.1f}"',
            f'y1="{y1:.1f}"',
            f'x2="{x2:.1f}"',
            f'y2="{y2:.1f}"',
            f'stroke="{stroke}"',
            f'stroke-width="{stroke_width}"',
        ]
        if dash:
            attrs.append(f'stroke-dasharray="{dash}"')
        if arrow_end:
            attrs.append(f'marker-end="{self._ensure_marker(stroke)}"')
        if arrow_start:
            attrs.append(f'marker-start="{self._ensure_marker(stroke)}"')
        self._body.append(f"<line {' '.join(attrs)} />")

    def path(
        self,
        d: str,
        *,
        fill: str = "none",
        stroke: str = PALETTE["ink_mid"],
        stroke_width: float = 1.6,
        dash: str = "",
        arrow_end: bool = False,
        opacity: float = 1.0,
    ) -> None:
        attrs = [
            f'd="{d}"',
            f'fill="{fill}"',
            f'stroke="{stroke}"',
            f'stroke-width="{stroke_width}"',
            'stroke-linecap="round"',
            'stroke-linejoin="round"',
        ]
        if dash:
            attrs.append(f'stroke-dasharray="{dash}"')
        if arrow_end:
            attrs.append(f'marker-end="{self._ensure_marker(stroke)}"')
        if opacity < 1.0:
            attrs.append(f'fill-opacity="{opacity:.2f}"')
        self._body.append(f"<path {' '.join(attrs)} />")

    def text(
        self,
        x: float,
        y: float,
        content: str,
        *,
        size: float = 12,
        weight: str = "400",
        fill: str = PALETTE["ink"],
        anchor: str = "start",
        mono: bool = False,
        italic: bool = False,
    ) -> None:
        family = FONT_MONO if mono else FONT_SANS
        style = "italic" if italic else "normal"
        self._body.append(
            f'<text x="{x:.1f}" y="{y:.1f}" font-family="{family}" font-size="{size}" '
            f'font-weight="{weight}" font-style="{style}" fill="{fill}" text-anchor="{anchor}">'
            f"{escape(content)}</text>"
        )

    def multiline_text(
        self,
        x: float,
        y: float,
        lines: Sequence[str],
        *,
        size: float = 11,
        line_height: float = 15,
        weight: str = "400",
        fill: str = PALETTE["ink_mid"],
        anchor: str = "start",
        mono: bool = False,
    ) -> None:
        for i, line in enumerate(lines):
            self.text(
                x,
                y + i * line_height,
                line,
                size=size,
                weight=weight,
                fill=fill,
                anchor=anchor,
                mono=mono,
            )

    def box(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        title: str,
        lines: Sequence[str] = (),
        *,
        fill: str = PALETTE["card"],
        stroke: str = PALETTE["border"],
        title_fill: str = PALETTE["ink"],
        badge: str = "",
        badge_fill: str = "",
        mono_lines: bool = False,
    ) -> None:
        """Draw a styled diagram node box with optional top-right badge and body lines."""
        self.rect(x, y, w, h, fill=fill, stroke=stroke, stroke_width=1.6, rx=8)
        self.text(x + 12, y + 21, title, size=12.5, weight="700", fill=title_fill)
        if badge:
            bw = max(44, len(badge) * 6.4 + 14)
            bx = x + w - bw - 8
            by = y + 7
            self.rect(
                bx,
                by,
                bw,
                18,
                fill=badge_fill or stroke,
                stroke="none",
                rx=9,
            )
            self.text(
                bx + bw / 2,
                by + 12.5,
                badge,
                size=9.5,
                weight="700",
                fill="#FFFFFF",
                anchor="middle",
            )
        if lines:
            self.line(x + 10, y + 29, x + w - 10, y + 29, stroke=stroke, stroke_width=0.7, dash="2,2")
            self.multiline_text(
                x + 12,
                y + 44,
                lines,
                size=10.5,
                line_height=14.5,
                fill=PALETTE["ink_mid"],
                mono=mono_lines,
            )

    def group_frame(
        self,
        x: float,
        y: float,
        w: float,
        h: float,
        label: str,
        *,
        fill: str = PALETTE["panel_neutral"],
        stroke: str = PALETTE["panel_neutral_stroke"],
    ) -> None:
        """Draw a dashed architectural boundary frame with header pill."""
        self.rect(x, y, w, h, fill=fill, stroke=stroke, stroke_width=1.5, rx=10, dash="6,4")
        pw = max(120, len(label) * 7.2 + 24)
        self.rect(x + 12, y - 11, pw, 22, fill=stroke, stroke="none", rx=11)
        self.text(x + 24, y + 4, label, size=11, weight="700", fill="#FFFFFF")

    def pill_label(
        self,
        cx: float,
        cy: float,
        text: str,
        *,
        fill: str = PALETTE["card"],
        stroke: str = PALETTE["border"],
        text_fill: str = PALETTE["ink"],
        size: float = 10,
    ) -> None:
        w = max(36, len(text) * (size * 0.60) + 14)
        h = size + 8
        self.rect(cx - w / 2, cy - h / 2, w, h, fill=fill, stroke=stroke, stroke_width=1.0, rx=h / 2)
        self.text(cx, cy + size * 0.35, text, size=size, weight="600", fill=text_fill, anchor="middle")

    def curved_arrow(
        self,
        x1: float,
        y1: float,
        x2: float,
        y2: float,
        *,
        bend: float = 0.0,
        stroke: str = PALETTE["ink_mid"],
        stroke_width: float = 1.6,
        dash: str = "",
        label: str = "",
        label_fill: str = PALETTE["ink"],
    ) -> None:
        """Draw a quadratic Bezier arrow with optional midpoint pill label."""
        mx = (x1 + x2) / 2.0
        my = (y1 + y2) / 2.0
        dx = x2 - x1
        dy = y2 - y1
        dist = max(1.0, (dx * dx + dy * dy) ** 0.5)
        nx = -dy / dist
        ny = dx / dist
        cx = mx + nx * bend
        cy = my + ny * bend
        d = f"M {x1:.1f} {y1:.1f} Q {cx:.1f} {cy:.1f} {x2:.1f} {y2:.1f}"
        self.path(d, stroke=stroke, stroke_width=stroke_width, dash=dash, arrow_end=True)
        if label:
            lx = 0.25 * x1 + 0.5 * cx + 0.25 * x2
            ly = 0.25 * y1 + 0.5 * cy + 0.25 * y2
            self.pill_label(lx, ly, label, stroke=stroke, text_fill=label_fill, size=9.5)

    def footer(self, text: str) -> None:
        self.line(24, self.height - 30, self.width - 24, self.height - 30, stroke=PALETTE["grid"], stroke_width=1.0)
        self.text(28, self.height - 12, text, size=10, fill=PALETTE["ink_light"], mono=True)

    def render(self) -> str:
        defs_block = f"<defs>{''.join(self._defs)}</defs>" if self._defs else ""
        return (
            f'<?xml version="1.0" encoding="UTF-8"?>\n'
            f'<svg xmlns="http://www.w3.org/2000/svg" '
            f'viewBox="0 0 {self.width} {self.height}" '
            f'width="{self.width}" height="{self.height}">\n'
            f"{defs_block}\n"
            + "\n".join(self._body)
            + "\n</svg>\n"
        )


def polyline_points(xs: Iterable[float], ys: Iterable[float]) -> str:
    return " ".join(f"{x:.1f},{y:.1f}" for x, y in zip(xs, ys))
