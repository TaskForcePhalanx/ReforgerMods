#!/usr/bin/env python3
"""Generate the body silhouette textures for TFP_MedicalMenu.

Every body part (hit zone group) gets two textures with the same size:
  TFP_BodyFigure_<Part>.png/.edds          white fill with a soft darker rim (tinted by health color in script)
  TFP_BodyFigure_<Part>_Outline.png/.edds  the same shape grown by OUTLINE px (tinted as border / selection)

Textures are cropped to the part, so the script places each part at its own rectangle.
The rectangles are printed at the end as Enforce Script lines for TFP_MedicalBodyFigure.c.

Coordinates below are in "figure pixels" (figure = 300 x 470 at 1920x1080 reference resolution).
Front view: the patient's RIGHT side is on the LEFT of the image.

Requirements: Python 3, numpy, scipy, Pillow.
Usage: python generate_body_figure.py   (writes into TFP_MedicalMenu/UI/Textures/TFP_MedicalMenu/BodyFigure)
"""

import hashlib
import os
import struct

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

FIG_W, FIG_H = 300, 470
SS = 8           # supersampling factor used for drawing
OUT_SCALE = 2    # texture pixels per figure pixel
OUTLINE = 2      # outline width in figure pixels
RIM = 5          # width of the darker rim inside the fill, figure pixels
RIM_SHADE = 0.85 # brightness at the very edge of the fill

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ADDON_DIR = os.path.join(REPO_ROOT, "TFP_MedicalMenu")
TEX_DIR_REL = "UI/Textures/TFP_MedicalMenu/BodyFigure"
TEX_DIR = os.path.join(ADDON_DIR, TEX_DIR_REL)


# ------------------------------------------------------------------------------------------------
# Drawing helpers (all coordinates in figure pixels)
def new_canvas():
	return Image.new("L", (FIG_W * SS, FIG_H * SS), 0)


def to_mask(img):
	return np.asarray(img) > 127


def smooth(mask, radius):
	"""Round off corners: blur + threshold."""
	if radius <= 0:
		return mask
	blurred = ndimage.gaussian_filter(mask.astype(np.float32), radius * SS / 2.0)
	return blurred > 0.5


def ellipse(cx, cy, rx, ry):
	img = new_canvas()
	ImageDraw.Draw(img).ellipse([(cx - rx) * SS, (cy - ry) * SS, (cx + rx) * SS, (cy + ry) * SS], fill=255)
	return to_mask(img)


def polygon(points, round_radius=0):
	img = new_canvas()
	ImageDraw.Draw(img).polygon([(x * SS, y * SS) for x, y in points], fill=255)
	return smooth(to_mask(img), round_radius)


def limb(chain):
	"""Tapered limb through (x, y, radius) points, drawn by stamping circles along each segment."""
	img = new_canvas()
	draw = ImageDraw.Draw(img)
	for (x0, y0, r0), (x1, y1, r1) in zip(chain, chain[1:]):
		steps = int(max(abs(x1 - x0), abs(y1 - y0)) * SS) + 1
		for i in range(steps + 1):
			t = i / steps
			x = (x0 + (x1 - x0) * t) * SS
			y = (y0 + (y1 - y0) * t) * SS
			r = (r0 + (r1 - r0) * t) * SS
			draw.ellipse([x - r, y - r, x + r, y + r], fill=255)
	return to_mask(img)


def mirror(chain_or_points):
	return [(FIG_W - p[0],) + tuple(p[1:]) for p in chain_or_points]


# ------------------------------------------------------------------------------------------------
# Body parts
#
# The whole body is drawn as ONE smooth silhouette (union of shapes, blurred and thresholded so the joints
# blend organically), then cut into the hit zone groups along a few lines with a small gap between parts.
# Shapes are given for the screen-right half (x >= 150) and mirrored.
SEAM = 3  # gap between neighboring parts, figure pixels

TORSO_R = [(150, 62), (160, 65), (174, 71), (190, 78), (199, 90), (198, 118), (191, 145), (183, 178),
	(181, 205), (183, 232), (182, 252), (170, 268), (150, 272)]
NECK = [(137, 46), (163, 46), (164, 74), (136, 74)]
JAW = [(131, 28), (169, 28), (167, 46), (158, 56), (142, 56), (133, 46)]
UPPER_ARM_R = [(210, 90, 16), (216, 120, 14), (220, 150, 12.5), (223, 176, 11)]
FOREARM_R = [(223, 176, 11), (226, 200, 11), (229, 228, 8.5), (231, 246, 7.5)]
HAND_R = (234, 263, 9, 15)
THIGH_R = [(168, 262, 21), (169, 290, 19.5), (168, 325, 16), (166, 362, 12.5)]
CALF_R = [(166, 362, 12.5), (167, 388, 13), (166, 415, 11), (164, 440, 9)]
BOOT_R = [(155, 438), (175, 438), (179, 463), (153, 463)]


# Anatomy hints baked into the fill as soft darker strokes (polylines, screen-right half, mirrored)
DETAIL_STROKES = [
	[(150, 102), (150, 214)],                                  # sternum / linea alba
	[(154, 128), (164, 133), (176, 132), (189, 122)],          # lower edge of the chest muscle
	[(157, 80), (170, 83), (186, 86)],                         # collar bone
	[(152, 150), (166, 148)], [(152, 166), (167, 165)], [(152, 182), (167, 182)], [(152, 198), (166, 199)],  # abs
	[(168, 146), (170, 175), (168, 205)],                      # side of the abs
	[(176, 206), (170, 228), (158, 248)],                      # iliac line
	[(198, 100), (205, 112), (214, 118)],                      # deltoid
	[(219, 188), (224, 192)],                                  # elbow
	[(160, 355), (166, 360), (172, 355)],                      # knee
	[(162, 300), (166, 330)],                                  # thigh muscle
	[(170, 385), (169, 410)],                                  # shin
]
DETAIL_STRENGTH = 0.16


def detail_map():
	img = new_canvas()
	draw = ImageDraw.Draw(img)
	for stroke in DETAIL_STROKES:
		for pts in (stroke, mirror(stroke)):
			draw.line([(x * SS, y * SS) for x, y in pts], fill=255, width=int(1.4 * SS), joint="curve")
	d = ndimage.gaussian_filter(np.asarray(img, np.float32) / 255, 1.3 * SS)
	return 1 - DETAIL_STRENGTH * np.clip(d / max(d.max(), 1e-6), 0, 1)


def half_and_mirror(chain):
	return limb(chain) | limb(mirror(chain))


_regions = None


def signed_distance(mask):
	"""Negative inside, positive outside (supersampled pixels)."""
	return ndimage.distance_transform_edt(~mask) - ndimage.distance_transform_edt(mask)


def body_regions():
	"""Returns {group: bool mask} of the split silhouette (cached)."""
	global _regions
	if _regions is not None:
		return _regions

	arms = half_and_mirror(UPPER_ARM_R) | half_and_mirror(FOREARM_R)
	arms |= ellipse(*HAND_R) | ellipse(FIG_W - HAND_R[0], HAND_R[1], HAND_R[2], HAND_R[3])
	rest = ellipse(150, 28, 19, 24) | polygon(JAW, 4) | polygon(NECK)
	rest |= polygon(TORSO_R + mirror(TORSO_R[::-1]))
	rest |= half_and_mirror(THIGH_R) | half_and_mirror(CALF_R)
	rest |= polygon(BOOT_R, 3) | polygon(mirror(BOOT_R), 3)
	body = arms | rest
	body = smooth(body, 4)

	# Pixel coordinates in figure pixels, measured from the center line
	ys, xs = np.mgrid[0:FIG_H * SS, 0:FIG_W * SS].astype(np.float32) / SS
	dx = np.abs(xs - 150)
	screen_right = xs >= 150

	head = ys < 72
	# Arms: every pixel that is closer to the arm shapes than to the rest of the body (natural shoulder crease)
	arm = ~head & (signed_distance(arms) < signed_distance(rest))
	# Hip cut from the outer hip (42 px from center, y 240) to the crotch (center, y 270)
	leg = ~head & ~arm & (ys > 270 - dx * (30 / 42))
	torso_any = ~head & ~arm & ~leg
	upper = torso_any & (ys < 178)
	lower = torso_any & ~upper

	labels = {
		"HEAD": head,
		"UPPERTORSO": upper,
		"LOWERTORSO": lower,
		"RIGHTARM": arm & ~screen_right,
		"LEFTARM": arm & screen_right,
		"RIGHTLEG": leg & ~screen_right,
		"LEFTLEG": leg & screen_right,
	}

	_regions = {}
	for group, region in labels.items():
		part = body & region
		others = body & ~region
		dist = ndimage.distance_transform_edt(~others) / SS
		_regions[group] = part & (dist > SEAM)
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
# Texture output
def downsample(arr, factor):
	h, w = arr.shape[:2]
	return arr.reshape(h // factor, factor, w // factor, factor, *arr.shape[2:]).mean(axis=(1, 3))


def make_rgba(alpha_ss, shade_ss):
	"""alpha_ss: bool mask, shade_ss: brightness 0..1 (both supersampled). Returns uint8 RGBA at OUT_SCALE."""
	f = SS // OUT_SCALE
	a = downsample(alpha_ss.astype(np.float32), f)
	premul = downsample(alpha_ss * shade_ss, f)
	shade = np.where(a > 0, premul / np.maximum(a, 1e-6), downsample(shade_ss, f))
	rgb = np.clip(shade * 255 + 0.5, 0, 255).astype(np.uint8)
	out = np.empty(a.shape + (4,), np.uint8)
	out[..., 0] = out[..., 1] = out[..., 2] = rgb
	out[..., 3] = np.clip(a * 255 + 0.5, 0, 255).astype(np.uint8)
	return out


def write_edds(path, img):
	"""Enfusion .edds: DDS header (with ENF1 marker) + DX10 header, uncompressed B8G8R8A8,
	mip table and mip data ordered from the smallest mip to the largest, every block stored as COPY."""
	mips = [img]
	while mips[-1].width > 1 or mips[-1].height > 1:
		w = max(1, mips[-1].width // 2)
		h = max(1, mips[-1].height // 2)
		mips.append(mips[-1].resize((w, h), Image.BOX))

	header = bytearray(148)
	struct.pack_into("<4sIIIIIII", header, 0, b"DDS ", 124, 0x000A100F, img.height, img.width, img.width * 4, 0, len(mips))
	header[36:40] = b"ENF1"
	struct.pack_into("<II4sIIIII", header, 76, 32, 0x4, b"DX10", 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
	struct.pack_into("<I", header, 108, 0x401008)  # COMPLEX | TEXTURE | MIPMAP
	struct.pack_into("<IIIII", header, 128, 87, 3, 0, 1, 0)  # DXGI_FORMAT_B8G8R8A8_UNORM, TEXTURE2D

	blocks = []
	for mip in reversed(mips):
		r, g, b, a = mip.split()
		blocks.append(Image.merge("RGBA", (b, g, r, a)).tobytes())

	with open(path, "wb") as f:
		f.write(header)
		for data in blocks:
			f.write(b"COPY" + struct.pack("<I", len(data)))
		for data in blocks:
			f.write(data)


META_TEMPLATE = """MetaFileClass {{
 Name "{{{guid}}}{path}"
 Configurations {{
  PNGResourceClass PC : "{{DC555BD399D92412}}Configs/System/ResourceTypes/PC/TextureUnspecified.conf" {{
  }}
  PNGResourceClass XBOX_ONE : "{{8F13AE697AE60784}}Configs/System/ResourceTypes/XBOX_ONE/TextureUnspecified.conf" {{
  }}
  PNGResourceClass XBOX_SERIES : "{{D28E01700D90F52C}}Configs/System/ResourceTypes/XBOX_SERIES/TextureUnspecified.conf" {{
  }}
  PNGResourceClass PS4 : "{{C6CD3D8752652D2A}}Configs/System/ResourceTypes/PS4/TextureUnspecified.conf" {{
  }}
  PNGResourceClass HEADLESS : "{{699C82A6807668A7}}Configs/System/ResourceTypes/HEADLESS/TextureUnspecified.conf" {{
  }}
  PNGResourceClass PS5 : "{{6248F71B9D7C1E93}}configs/ResourceTypes/PS5/TextureUnspecified.conf" {{
  }}
 }}
}}
"""


def write_texture(name, rgba):
	rel = f"{TEX_DIR_REL}/{name}.edds"
	img = Image.fromarray(rgba, "RGBA")
	img.save(os.path.join(TEX_DIR, name + ".png"))
	write_edds(os.path.join(TEX_DIR, name + ".edds"), img)

	# Stable GUID derived from the path, so re-running the script keeps resource references valid
	guid = hashlib.md5(("TFP_" + rel).encode()).hexdigest()[:16].upper()
	with open(os.path.join(TEX_DIR, name + ".edds.meta"), "w", newline="\n") as f:
		f.write(META_TEMPLATE.format(guid=guid, path=rel))
	return "{%s}%s" % (guid, rel)


def main():
	os.makedirs(TEX_DIR, exist_ok=True)
	lines = []
	preview = Image.new("RGBA", (FIG_W * OUT_SCALE, FIG_H * OUT_SCALE), (40, 44, 48, 255))

	details = detail_map()
	for name, group in PARTS:
		mask = body_regions()[group]
		dist_out = ndimage.distance_transform_edt(~mask) / SS
		dist_in = ndimage.distance_transform_edt(mask) / SS
		outline = dist_out <= OUTLINE

		ys, xs = np.nonzero(outline)
		x0 = max(0, xs.min() // SS - 1)
		y0 = max(0, ys.min() // SS - 1)
		x1 = min(FIG_W, xs.max() // SS + 2)
		y1 = min(FIG_H, ys.max() // SS + 2)
		crop = np.s_[y0 * SS:y1 * SS, x0 * SS:x1 * SS]

		t = np.clip(dist_in[crop] / RIM, 0, 1)
		shade = (RIM_SHADE + (1 - RIM_SHADE) * (t * t * (3 - 2 * t))) * details[crop]
		fill_rgba = make_rgba(mask[crop], shade)
		outline_rgba = make_rgba(outline[crop], np.ones(shade.shape, np.float32))

		fill_res = write_texture(f"TFP_BodyFigure_{name}", fill_rgba)
		outline_res = write_texture(f"TFP_BodyFigure_{name}_Outline", outline_rgba)

		lines.append(
			f'CreatePart(ECharacterHitZoneGroup.{group}, {x0}, {y0}, {x1 - x0}, {y1 - y0}, "{fill_res}", "{outline_res}");'
		)

		# Preview: dark outline + green fill
		pos = (x0 * OUT_SCALE, y0 * OUT_SCALE)
		for rgba, color in ((outline_rgba, (25, 25, 25)), (fill_rgba, (95, 175, 70))):
			tinted = rgba.astype(np.float32)
			tinted[..., :3] *= np.array(color, np.float32) / 255
			layer = Image.fromarray(tinted.astype(np.uint8), "RGBA")
			preview.alpha_composite(layer, pos)

	preview.save(os.path.join(os.path.dirname(__file__), "preview.png"))
	print("\n".join(lines))


if __name__ == "__main__":
	main()
