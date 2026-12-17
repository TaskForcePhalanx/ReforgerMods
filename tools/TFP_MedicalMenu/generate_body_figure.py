#!/usr/bin/env python3
"""Generate the body figure textures for TFP_MedicalMenu from body_source.png.

body_source.png is the front view drawing made by Pascal (TFP). The script
  1. cuts the figure out of the dark background,
  2. removes the baked-in highlights of the drawing (red arm, white outline),
  3. turns it into a grayscale shading texture (tinted by health color in script),
  4. splits it into the 7 hit zone groups with a small seam between neighboring parts.

Every body part gets two textures with the same size:
  TFP_BodyFigure_<Part>.png/.edds          grayscale fill (tinted by health color in script)
  TFP_BodyFigure_<Part>_Outline.png/.edds  the same shape grown by OUTLINE px (tinted as border / selection)

Textures are cropped to the part, so the script places each part at its own rectangle.
The rectangles are printed at the end as Enforce Script lines for TFP_MedicalBodyFigure.c.

Figure coordinates: figure = 300 x 470 "figure pixels" at 1920x1080 reference resolution.
Front view: the patient's RIGHT side is on the LEFT of the image.

Requirements: Python 3, numpy, scipy, Pillow, opencv-python-headless.
Usage: python generate_body_figure.py   (writes into TFP_MedicalMenu/UI/Textures/TFP_MedicalMenu/BodyFigure)
"""

import hashlib
import io
import os
import struct

import cv2
import numpy as np
from PIL import Image
from scipy import ndimage

FIG_W, FIG_H = 300, 470
SS = 4           # working resolution: pixels per figure pixel
OUT_SCALE = 2    # texture pixels per figure pixel
OUTLINE = 2      # outline width in figure pixels
SEAM = 2.5       # gap between neighboring parts, figure pixels

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ADDON_DIR = os.path.join(REPO_ROOT, "TFP_MedicalMenu")
TEX_DIR_REL = "UI/Textures/TFP_MedicalMenu/BodyFigure"
TEX_DIR = os.path.join(ADDON_DIR, TEX_DIR_REL)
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


def bc3_blocks(img):
	"""BC3 (DXT5) block data of one mip level, without any file header (Pillow writes the DDS container)."""
	buf = io.BytesIO()
	img.save(buf, "DDS", pixel_format="DXT5")
	data = buf.getvalue()
	size = max(1, (img.width + 3) // 4) * max(1, (img.height + 3) // 4) * 16
	assert len(data) == 128 + size, (len(data), size)
	return data[128:]


def write_edds(path, img):
	"""Enfusion .edds, laid out like the vanilla/ACE textures: DDS header with ENF1 marker, DX10 header,
	mip table and mip data ordered from the smallest mip to the largest, every block stored as COPY.
	Format: BC3 (DXGI 77), which keeps the alpha channel."""
	mips = [img]
	while mips[-1].width > 1 or mips[-1].height > 1:
		w = max(1, mips[-1].width // 2)
		h = max(1, mips[-1].height // 2)
		mips.append(mips[-1].resize((w, h), Image.BOX))

	blocks = [bc3_blocks(mip) for mip in reversed(mips)]

	header = bytearray(148)
	# flags: CAPS | HEIGHT | WIDTH | PIXELFORMAT | MIPMAPCOUNT | LINEARSIZE, linear size = size of the largest mip
	struct.pack_into("<4sIIIIIII", header, 0, b"DDS ", 124, 0x000A1007, img.height, img.width, len(blocks[-1]), 0, len(mips))
	header[36:40] = b"ENF1"
	struct.pack_into("<II4s", header, 76, 32, 0x4, b"DX10")  # pixel format: FourCC DX10, no masks
	struct.pack_into("<I", header, 108, 0x401008)  # COMPLEX | TEXTURE | MIPMAP
	struct.pack_into("<IIIII", header, 128, 77, 3, 0, 1, 0)  # DXGI_FORMAT_BC3_UNORM, TEXTURE2D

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

	regions, shade_all = body_regions()
	for name, group in PARTS:
		mask = regions[group]
		dist_out = ndimage.distance_transform_edt(~mask) / SS
		outline = dist_out <= OUTLINE

		ys, xs = np.nonzero(outline)
		x0 = max(0, xs.min() // SS - 1)
		y0 = max(0, ys.min() // SS - 1)
		x1 = min(FIG_W, xs.max() // SS + 2)
		y1 = min(FIG_H, ys.max() // SS + 2)
		crop = np.s_[y0 * SS:y1 * SS, x0 * SS:x1 * SS]

		shade = shade_all[crop]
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
