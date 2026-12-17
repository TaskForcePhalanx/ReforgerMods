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
OUTLINE = 3      # outline width in figure pixels
RIM = 6          # width of the darker rim inside the fill, figure pixels
RIM_SHADE = 0.78 # brightness at the very edge of the fill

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
def head():
	return ellipse(150, 32, 24, 29) | polygon([(141, 52), (159, 52), (160, 78), (140, 78)], 3)


def upper_torso():
	return polygon([(118, 82), (182, 82), (199, 88), (204, 104), (198, 150), (188, 190), (112, 190), (102, 150), (96, 104), (101, 88)], 7)


def lower_torso():
	return polygon([(112, 194), (188, 194), (196, 236), (197, 262), (103, 262), (104, 236)], 6)


ARM_R = [(81, 101, 14.5), (76, 140, 12.5), (71, 180, 10.5), (66, 246, 8)]
HAND_R = (64, 260, 8.5, 13)


def right_arm():
	return limb(ARM_R) | ellipse(*HAND_R)


def left_arm():
	cx, cy, rx, ry = HAND_R
	return limb(mirror(ARM_R)) | ellipse(FIG_W - cx, cy, rx, ry)


HIP_R = [(106, 266), (146, 266), (146, 286), (106, 286)]
LEG_R = [(126, 286, 20), (126, 330, 17), (125, 372, 12.5), (125, 400, 12.5), (123, 446, 8.5)]
FOOT_R = (119, 456, 13, 7)


def right_leg():
	return smooth(polygon(HIP_R) | limb(LEG_R), 3) | ellipse(*FOOT_R)


def left_leg():
	cx, cy, rx, ry = FOOT_R
	return smooth(polygon(mirror(HIP_R)) | limb(mirror(LEG_R)), 3) | ellipse(FIG_W - cx, cy, rx, ry)


# name used in files, ECharacterHitZoneGroup, mask
PARTS = [
	("Head", "HEAD", head),
	("UpperTorso", "UPPERTORSO", upper_torso),
	("LowerTorso", "LOWERTORSO", lower_torso),
	("RightArm", "RIGHTARM", right_arm),
	("LeftArm", "LEFTARM", left_arm),
	("RightLeg", "RIGHTLEG", right_leg),
	("LeftLeg", "LEFTLEG", left_leg),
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

	for name, group, fn in PARTS:
		mask = fn()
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
		shade = RIM_SHADE + (1 - RIM_SHADE) * (t * t * (3 - 2 * t))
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
