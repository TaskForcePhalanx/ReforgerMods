#!/usr/bin/env python3
"""Generate the body figure shapes for TFP_MedicalBodyFigure from body_source.png.

The figure is drawn from script with a CanvasWidget (filled triangle meshes + outlines), so there are NO texture
files and nothing has to be imported in Workbench. body_source.png is the front view drawing made by Pascal (TFP).
The script
  1. cuts the figure out of the dark background,
  2. splits it into the 7 hit zone groups with a small seam between neighboring parts,
  3. traces each part as a simplified outline polygon and triangulates it (ear clipping),
  4. writes scripts/Game/TFP_MedicalMenu/UI/TFP_MedicalBodyFigureShapes.c (outlines, triangles, icon positions).

Figure coordinates: figure = 300 x 470 "figure pixels" at 1920x1080 reference resolution.
Front view: the patient's RIGHT side is on the LEFT of the image.

Requirements: Python 3, numpy, scipy, Pillow, opencv-python-headless.
Usage: python generate_body_figure.py
"""

import os

import cv2
import numpy as np
from PIL import Image
from scipy import ndimage

FIG_W, FIG_H = 300, 470
SS = 4           # working resolution: pixels per figure pixel
SIMPLIFY = 0.3   # outline simplification tolerance in figure pixels
SEAM = 2.5       # gap between neighboring parts, figure pixels

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ADDON_DIR = os.path.join(REPO_ROOT, "TFP_MedicalMenu")
SHAPES_FILE = os.path.join(ADDON_DIR, "scripts", "Game", "TFP_MedicalMenu", "UI", "TFP_MedicalBodyFigureShapes.c")
SOURCE = os.path.join(os.path.dirname(__file__), "body_source.png")

# Source drawing: center line of the body and where its top lands in the figure
SRC_CENTER_X = 163.5
SRC_OFFSET_Y = -23     # figure y = source y + SRC_OFFSET_Y
SRC_SCALE = 1.0        # figure pixels per source pixel

# Cut lines, in source pixels. dx = distance from the center line.
HEAD_CUT_Y = 93                    # below the neck
ARM_CUT = ((98, 33.5), (174, 44.5))  # shoulder crease: (y, dx) at top and at the armpit; below: dx > 44.5
UPPER_LOWER_TORSO_Y = 180          # below the ribs
HIP_CUT = ((240, 42), (264, 0))    # (y, dx) at the outer hip and at the crotch


# ------------------------------------------------------------------------------------------------
def load_source():
	"""Returns (mask, shade) of the cleaned source drawing at source resolution."""
	rgb = np.asarray(Image.open(SOURCE).convert("RGB")).astype(np.int32)
	r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]

	red = (r > 150) & (g < 90)                         # highlighted arm in the drawing
	white = (r > 170) & (g > 170) & (b > 170)          # selection outline in the drawing
	skin = (r > 110) & (r - g > 25) & ~red

	# Figure mask: largest connected blob of skin + highlight, white outline bridged by closing
	body = skin | red
	body = ndimage.binary_closing(body, iterations=3)
	labels, count = ndimage.label(body)
	sizes = ndimage.sum(body, labels, range(1, count + 1))
	body = ndimage.binary_fill_holes(labels == np.argmax(sizes) + 1)

	# Shading from skin brightness
	lum = (0.3 * r + 0.59 * g + 0.11 * b).astype(np.float32)

	# Red arm: take the shading of the other arm (mirrored)
	h, w = lum.shape
	ys, xs = np.nonzero(red)
	mx = np.round(2 * SRC_CENTER_X - xs).astype(int)
	ok = (mx >= 0) & (mx < w) & skin[ys, np.clip(mx, 0, w - 1)]
	lum[ys[ok], xs[ok]] = lum[ys[ok], mx[ok]]
	# Anti-aliased pixels of the white outline are pinkish-white: treat the whole outline band as unknown
	fixed = skin & ~ndimage.binary_dilation(white, iterations=2)
	fixed[ys[ok], xs[ok]] = True

	# Everything else inside the body that is not clean skin (white outline, leftovers): inpaint
	holes = (body & ~fixed).astype(np.uint8) * 255
	lum8 = np.clip(lum, 0, 255).astype(np.uint8)
	lum = cv2.inpaint(lum8, holes, 3, cv2.INPAINT_TELEA).astype(np.float32)

	# Normalize: bright skin -> 1.0, keep the drawing's contrast a bit stronger
	ref = np.percentile(lum[body], 97)
	shade = np.clip(lum / ref, 0, 1) ** 1.3
	shade = np.clip(shade, 0.3, 1.0)
	return body, shade


def to_figure(arr, order):
	"""Place a source-resolution array onto the figure canvas at working resolution."""
	h, w = arr.shape
	scale = SRC_SCALE * SS
	out = np.zeros((FIG_H * SS, FIG_W * SS), np.float32)
	# Affine: figure_ss = (src - (center, 0)) * scale + ((150, offset) * SS)
	tx = 150 * SS - SRC_CENTER_X * scale
	ty = SRC_OFFSET_Y * SS
	m = np.array([[scale, 0, tx], [0, scale, ty]], np.float32)
	flags = cv2.INTER_CUBIC if order else cv2.INTER_LINEAR
	return cv2.warpAffine(arr.astype(np.float32), m, (FIG_W * SS, FIG_H * SS), flags=flags, borderValue=0)


_regions = None


def body_regions():
	"""Returns (regions {group: bool mask}, shade) at working resolution (cached)."""
	global _regions
	if _regions is not None:
		return _regions

	src_body, src_shade = load_source()
	# Smooth edges: upsample the mask as float, then threshold
	soft = ndimage.gaussian_filter(to_figure(src_body.astype(np.float32), 1), SS * 1.2)
	body = soft > 0.5
	shade = np.clip(to_figure(src_shade, 1), 0.3, 1.0)

	# Source coordinates of every working pixel
	ys, xs = np.mgrid[0:FIG_H * SS, 0:FIG_W * SS].astype(np.float32)
	sx = (xs / SS - 150) / SRC_SCALE + SRC_CENTER_X
	sy = (ys / SS - SRC_OFFSET_Y) / SRC_SCALE
	dx = np.abs(sx - SRC_CENTER_X)
	screen_right = sx >= SRC_CENTER_X

	(ay0, adx0), (ay1, adx1) = ARM_CUT
	arm_dx = np.where(sy < ay1, adx0 + (np.clip(sy, ay0, ay1) - ay0) * (adx1 - adx0) / (ay1 - ay0), adx1)
	arm_dx = np.where(sy > 230, 52, arm_dx)  # hands hang far out, keep the hips out of the arms
	(hy0, hdx0), (hy1, hdx1) = HIP_CUT

	head = sy < HEAD_CUT_Y
	arm = ~head & (dx > arm_dx) & (sy < 320)
	leg = ~head & ~arm & (sy > hy1 + (hy0 - hy1) * dx / hdx0)
	torso = ~head & ~arm & ~leg
	upper = torso & (sy < UPPER_LOWER_TORSO_Y)
	lower = torso & ~upper

	labels = {
		"HEAD": head,
		"UPPERTORSO": upper,
		"LOWERTORSO": lower,
		"RIGHTARM": arm & ~screen_right,
		"LEFTARM": arm & screen_right,
		"RIGHTLEG": leg & ~screen_right,
		"LEFTLEG": leg & screen_right,
	}

	regions = {}
	for group, region in labels.items():
		part = body & region
		others = body & ~region
		dist = ndimage.distance_transform_edt(~others) / SS
		regions[group] = part & (dist > SEAM)

	_regions = (regions, shade)
	return _regions


# Created in this order: later parts are on top, so their click areas win where the rectangles overlap
# name used in files, ECharacterHitZoneGroup
PARTS = [
	("UpperTorso", "UPPERTORSO"),
	("LowerTorso", "LOWERTORSO"),
	("Head", "HEAD"),
	("RightArm", "RIGHTARM"),
	("LeftArm", "LEFTARM"),
	("RightLeg", "RIGHTLEG"),
	("LeftLeg", "LEFTLEG"),
]


# ------------------------------------------------------------------------------------------------
# Outline tracing and triangulation
def trace_outline(mask):
	"""Largest outer contour of the mask as a simplified polygon [(x, y), ...] in figure pixels, counter-clockwise on screen."""
	contours, _ = cv2.findContours(mask.astype(np.uint8) * 255, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
	contour = max(contours, key=cv2.contourArea)
	approx = cv2.approxPolyDP(contour, SIMPLIFY * SS, True)[:, 0, :].astype(np.float64)
	pts = [((x + 0.5) / SS, (y + 0.5) / SS) for x, y in approx]
	if signed_area(pts) < 0:
		pts.reverse()
	return pts


def signed_area(pts):
	return 0.5 * sum(pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1] for i in range(len(pts)))


def cross(o, a, b):
	return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def in_triangle(p, a, b, c):
	return cross(a, b, p) >= 0 and cross(b, c, p) >= 0 and cross(c, a, p) >= 0


def triangulate(pts):
	"""Ear clipping of a simple polygon (positive signed area). Returns index triples."""
	index = list(range(len(pts)))
	triangles = []
	guard = 0
	while len(index) > 3 and guard < 100000:
		guard += 1
		clipped = False
		for k in range(len(index)):
			i0, i1, i2 = index[k - 1], index[k], index[(k + 1) % len(index)]
			a, b, c = pts[i0], pts[i1], pts[i2]
			if cross(a, b, c) <= 1e-9:
				continue
			if any(in_triangle(pts[j], a, b, c) for j in index if j not in (i0, i1, i2)):
				continue
			triangles.append((i0, i1, i2))
			del index[k]
			clipped = True
			break
		if not clipped:
			# degenerate leftovers: drop the flattest vertex
			k = min(range(len(index)), key=lambda k: abs(cross(pts[index[k - 1]], pts[index[k]], pts[index[(k + 1) % len(index)]])))
			del index[k]
	if len(index) == 3:
		triangles.append(tuple(index))
	return triangles


def fmt_floats(values):
	return ", ".join(("%.1f" % v).rstrip("0").rstrip(".") if "." in ("%.1f" % v) else "%d" % v for v in values)


def main():
	regions, _ = body_regions()
	out = []
	preview = Image.new("RGB", (FIG_W * 2, FIG_H * 2), (40, 44, 48))
	from PIL import ImageDraw
	draw = ImageDraw.Draw(preview)

	for name, group in PARTS:
		mask = regions[group]
		pts = trace_outline(mask)
		tris = triangulate(pts)
		area = signed_area(pts)
		tri_area = sum(abs(cross(pts[a], pts[b], pts[c])) / 2 for a, b, c in tris)
		assert abs(area - tri_area) / area < 0.02, (name, area, tri_area)

		ys, xs = np.nonzero(mask)
		cx, cy = xs.mean() / SS, ys.mean() / SS
		flat = [v for p in pts for v in p]
		indices = [i for t in tris for i in t]
		out.append((group, flat, indices, cx, cy))
		print("%-10s %3d outline points, %3d triangles" % (name, len(pts), len(tris)))

		draw.polygon([(x * 2, y * 2) for x, y in pts], fill=(95, 175, 70), outline=(25, 25, 25))
	preview.save(os.path.join(os.path.dirname(__file__), "preview.png"))

	lines = [
		"// GENERATED by tools/TFP_MedicalMenu/generate_body_figure.py from body_source.png - do not edit by hand.",
		"//! Outline polygons and triangle meshes of the body figure parts, in figure coordinates",
		"//! (300 x 470, patient's right side on the left). Used by TFP_MedicalBodyFigure.",
		"//! The data is stored as strings and parsed at runtime: big array initializers are compiled into one",
		"//! function and hit the engine's 'Too many instructions per function' limit.",
		"class TFP_MedicalBodyFigureShapes",
		"{",
	]
	for group, flat, indices, cx, cy in out:
		lines += [
			"\tprotected static string %s_Outline()" % group,
			"\t{",
			"\t\treturn \"%s\";" % fmt_floats(flat).replace(",", ""),
			"\t}",
			"",
			"\tprotected static string %s_Triangles()" % group,
			"\t{",
			"\t\treturn \"%s\";" % " ".join(str(i) for i in indices),
			"\t}",
			"",
		]
	lines += [
		"\t//------------------------------------------------------------------------------------------------",
		"\t//! Outline (x0, y0, x1, y1, ...), triangle indices into the outline points (every triangle in both",
		"\t//! windings, so the fill is visible whether or not the canvas culls back faces) and icon center of a body part",
		"\tstatic bool Get(ECharacterHitZoneGroup group, out array<float> outline, out array<int> triangles, out float centerX, out float centerY)",
		"\t{",
		"\t\tstring outlineText, triangleText;",
		"",
		"\t\tswitch (group)",
		"\t\t{",
	]
	for group, flat, indices, cx, cy in out:
		lines += [
			"\t\t\tcase ECharacterHitZoneGroup.%s:" % group,
			"\t\t\t\toutlineText = %s_Outline();" % group,
			"\t\t\t\ttriangleText = %s_Triangles();" % group,
			"\t\t\t\tcenterX = %.1f;" % cx,
			"\t\t\t\tcenterY = %.1f;" % cy,
			"\t\t\t\tbreak;",
			"",
		]
	lines += [
		"\t\t\tdefault:",
		"\t\t\t\treturn false;",
		"\t\t}",
		"",
		"\t\tarray<string> tokens = {};",
		"",
		"\t\toutline = new array<float>();",
		"\t\toutlineText.Split(\" \", tokens, true);",
		"\t\tforeach (string token : tokens)",
		"\t\t{",
		"\t\t\toutline.Insert(token.ToFloat());",
		"\t\t}",
		"",
		"\t\ttriangles = new array<int>();",
		"\t\ttokens.Clear();",
		"\t\ttriangleText.Split(\" \", tokens, true);",
		"\t\tfor (int i = 0; i + 2 < tokens.Count(); i += 3)",
		"\t\t{",
		"\t\t\tint a = tokens[i].ToInt();",
		"\t\t\tint b = tokens[i + 1].ToInt();",
		"\t\t\tint c = tokens[i + 2].ToInt();",
		"\t\t\ttriangles.Insert(a);",
		"\t\t\ttriangles.Insert(b);",
		"\t\t\ttriangles.Insert(c);",
		"\t\t\ttriangles.Insert(a);",
		"\t\t\ttriangles.Insert(c);",
		"\t\t\ttriangles.Insert(b);",
		"\t\t}",
		"",
		"\t\treturn true;",
		"\t}",
		"}",
		"",
	]
	with open(SHAPES_FILE, "w", newline="\n") as f:
		f.write("\n".join(lines))
	print("wrote", os.path.relpath(SHAPES_FILE, REPO_ROOT))


if __name__ == "__main__":
	main()
