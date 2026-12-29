# Dresses the open level Maps/Arena with the desert arena: rocks, floor, lights, fog (spec Q-046). build_dragon_arena.py calls dress().
# Needs the assets of build_arena_assets.py, context/out/arena/export (export_arena_blend.py) and the drifts of build_arena_drifts.py.
# It takes nothing from the level: every value is here or in the export folder, so a second run gives the same level.
# The lighting channels: 0 the world, 1 the sun pools that the floor, the rocks and the knight get, 2 the lights that only the characters get.
import hashlib
import json
import math
import random

import unreal

SCRIPTS = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/'
ASSETS = {'__name__': 'build_arena_assets'}
exec(open(SCRIPTS + 'Arena/build_arena_assets.py', encoding='utf-8').read(), ASSETS)
ORIGIN = unreal.Vector(*ASSETS['CENTER'])
FOLDER = 'Arena'
BOUNDARY_SETTINGS = '/Game/_BossFight/Maps/DA_Arena_Boundary'
# More rocks than the exported scene has: they close the ring (spec Q-047). standing() turns a row into a row of the exported scene. The columns:
# module, group, azimuth from the centre in degrees, distance from the centre in m, bottom in m, height in m, width (1 keeps the form of the module),
# yaw, lean, azimuth it leans to, all in degrees. A group 'Far' or 'Pebble' has no collision.
# At 142 to 194 degrees the exported ring is open to the ground. There a row of low rocks in three groups stands before buttresses and high cliffs.
# The bottoms are deep: the ground falls 70 m behind the edge there. The other rows fill the low places at 7-24, 77-92, 202-213, 239-252, 274-294, 329-342.
# The 'Far' rows stand 212 to 350 m away, behind everything: they close the slits between the cliffs and leave the sky only at the top.
EXTRA_ROCKS = (
    ('block_1', 'Far', 1.8, 350.1, -10, 276.6, 0.6, 112, 3, 184), ('horn_1', 'Far', 7.1, 318.5, -10, 257, 0.6, 19, 1, 183),
    ('block_1', 'Far', 7.5, 298.1, -10, 241.3, 0.48, 294, 4, 99), ('block_1', 'Wall', 8.4, 138.7, -6, 60.8, 0.67, 18, 7, 315),
    ('horn_2', 'Far', 11.7, 311.8, -10, 273.1, 0.51, 246, 1, 308), ('horn_2', 'Wall', 11.8, 143.9, -6, 64.8, 0.84, 21, 7, 284),
    ('horn_2', 'Front', 12, 105.3, -3, 19.9, 0.65, 300, 9, 245), ('horn_1', 'Far', 14.3, 300.6, -10, 236.4, 0.59, 160, 0, 80),
    ('horn_4', 'Wall', 14.8, 144.3, -6, 68.7, 0.81, 218, 2, 317), ('flat_1', 'Front', 14.9, 106.7, -3, 17.8, 0.62, 27, 7, 269),
    ('horn_2', 'Front', 15.1, 114, -3, 19.9, 0.94, 110, 10, 317), ('horn_3', 'Wall', 16.3, 141.5, -6, 63, 0.9, 96, 4, 267),
    ('flat_1', 'Front', 16.9, 117.7, -3, 17.1, 0.87, 38, 12, 283), ('horn_3', 'Far', 17.4, 313, -10, 276, 0.52, 254, 2, 299),
    ('horn_1', 'Front', 19.1, 118, -3, 19.5, 0.93, 314, 8, 324), ('horn_1', 'Wall', 19.2, 144.8, -6, 66.9, 0.62, 97, 5, 249),
    ('horn_1', 'Front', 20.3, 106.5, -3, 21.5, 0.6, 136, 13, 310), ('horn_3', 'Far', 21.4, 215.2, -10, 255, 0.55, 181, 1, 98),
    ('block_1', 'Far', 21.7, 236.7, -10, 268.3, 0.5, 235, 4, 170), ('block_1', 'Wall', 21.9, 130.3, -6, 67.4, 0.66, 70, 5, 289),
    ('block_1', 'Far', 27.4, 219.1, -10, 198, 0.46, 108, 4, 240), ('horn_4', 'Far', 44.4, 217.6, -10, 182, 0.43, 330, 0, 327),
    ('horn_4', 'Far', 47.7, 231.8, -10, 207.9, 0.5, 91, 3, 139), ('horn_2', 'Far', 49.8, 215, -10, 183.4, 0.56, 31, 1, 272),
    ('horn_3', 'Far', 51.8, 238, -10, 187.7, 0.47, 15, 1, 263), ('block_1', 'Far', 57.3, 214.2, -10, 197.8, 0.58, 356, 0, 166),
    ('block_1', 'Far', 63.1, 240.7, -10, 236, 0.59, 308, 1, 24), ('horn_4', 'Far', 65.1, 212.7, -10, 220.7, 0.43, 280, 4, 115),
    ('horn_2', 'Far', 67.4, 232, -10, 255.8, 0.52, 222, 3, 353), ('horn_1', 'Far', 70.8, 218.1, -10, 204.1, 0.57, 246, 2, 343),
    ('horn_1', 'Far', 71.5, 232, -10, 235.9, 0.6, 159, 3, 200), ('block_1', 'Wall', 78.9, 141.4, -6, 54.5, 0.72, 246, 1, 11),
    ('horn_4', 'Front', 80.5, 109.5, -3, 22.8, 0.82, 86, 7, 16), ('horn_2', 'Wall', 81.2, 147, -6, 65.1, 0.62, 326, 4, 358),
    ('horn_1', 'Foot', 81.2, 94.7, -2, 5, 0.64, 195, 9, 318), ('flat_1', 'Foot', 83.3, 93.9, -2, 9.1, 0.74, 122, 16, 0),
    ('block_1', 'Far', 83.9, 255.7, -10, 209.7, 0.51, 7, 2, 52), ('horn_4', 'Wall', 84.5, 131.8, -6, 62, 0.8, 327, 2, 334),
    ('horn_3', 'Front', 85.5, 102.7, -3, 27.2, 0.78, 261, 13, 6), ('horn_3', 'Far', 86, 241.6, -10, 194.4, 0.5, 241, 2, 92),
    ('horn_3', 'Front', 86.8, 103.7, -3, 18.7, 0.89, 120, 10, 344), ('horn_2', 'Foot', 87.1, 95.9, -2, 8.1, 0.85, 277, 11, 39),
    ('horn_3', 'Far', 87.1, 257.4, -10, 206.8, 0.48, 199, 2, 55), ('block_1', 'Front', 87.4, 105, -3, 19.2, 0.8, 71, 13, 337),
    ('block_1', 'Wall', 88.3, 141.2, -6, 60.9, 0.74, 73, 1, 15), ('horn_2', 'Front', 89, 108.4, -3, 23.4, 0.87, 148, 10, 331),
    ('horn_2', 'Wall', 90.6, 137.5, -6, 56.1, 0.78, 230, 5, 356), ('flat_1', 'Front', 91.8, 112.4, -3, 21, 0.87, 326, 11, 22),
    ('block_1', 'Far', 93.3, 250.1, -10, 188.5, 0.46, 209, 2, 13), ('block_1', 'Front', 94.2, 107.4, -3, 17.3, 0.86, 326, 8, 333),
    ('horn_2', 'Far', 101.8, 217.4, -10, 184.7, 0.58, 117, 2, 219), ('horn_2', 'Far', 101.9, 229.1, -10, 214.2, 0.48, 174, 4, 73),
    ('block_1', 'Far', 107.9, 232.9, -10, 238.7, 0.55, 201, 1, 222), ('horn_1', 'Far', 108.4, 215.2, -10, 216.8, 0.56, 26, 4, 205),
    ('horn_3', 'Far', 113.8, 241.1, -10, 231.8, 0.6, 358, 2, 300), ('horn_3', 'Far', 115.3, 219.5, -10, 220.8, 0.43, 153, 3, 295),
    ('horn_4', 'Far', 117.8, 241.2, -10, 222.7, 0.54, 243, 1, 9), ('horn_2', 'Far', 122.6, 228.1, -10, 207.7, 0.49, 345, 0, 190),
    ('horn_2', 'Far', 122.7, 213.1, -10, 200.4, 0.57, 62, 1, 58), ('block_1', 'Far', 126.7, 233.6, -10, 223.4, 0.59, 298, 3, 355),
    ('block_1', 'Far', 129.8, 212.7, -10, 202.7, 0.49, 131, 1, 349), ('horn_1', 'Far', 136, 223.8, -10, 177.4, 0.45, 164, 3, 14),
    ('horn_4', 'Far', 137, 239.8, -10, 174.6, 0.52, 324, 2, 3), ('horn_1', 'Wall', 143, 183.7, -20, 164.8, 0.59, 68, 4, 333),
    ('horn_3', 'Front', 143.7, 97.2, -15, 38.5, 0.81, 324, 16, 77), ('horn_1', 'Wall', 144.1, 140, -20, 71.4, 0.63, 139, 7, 91),
    ('horn_3', 'Heap', 144.6, 87.4, -1.5, 4.1, 1.12, 230, 31, 222), ('horn_1', 'Front', 145.6, 99.6, -15, 43.3, 0.71, 210, 13, 85),
    ('horn_2', 'Foot', 146.6, 91.5, -9, 17.3, 0.89, 272, 18, 15), ('horn_4', 'Wall', 146.7, 131.9, -20, 70.6, 0.73, 199, 7, 66),
    ('block_1', 'Foot', 147.1, 92.4, -9, 15.8, 0.92, 326, 10, 96), ('block_1', 'Wall', 147.2, 179.9, -20, 182.1, 0.44, 291, 3, 67),
    ('horn_2', 'Front', 147.5, 100.6, -15, 38, 0.72, 265, 12, 97), ('flat_4', 'Heap', 147.5, 90.6, -1.5, 4.4, 1.11, 125, 17, 308),
    ('flat_1', 'Heap', 149.4, 90.5, -1.5, 4.2, 0.87, 86, 39, 70), ('block_1', 'Wall', 149.5, 131.2, -20, 71.8, 0.61, 347, 4, 26),
    ('horn_2', 'Wall', 150.2, 191.2, -20, 180.5, 0.55, 224, 4, 347), ('horn_4', 'Front', 150.6, 96.8, -15, 43.9, 0.63, 8, 17, 27),
    ('horn_3', 'Far', 150.9, 213.1, -10, 195.9, 0.52, 170, 4, 350), ('horn_3', 'Heap', 151, 88.9, -1.5, 3, 1.15, 72, 35, 300),
    ('flat_1', 'Foot', 152.3, 93.9, -9, 17.5, 0.95, 2, 18, 10), ('horn_2', 'Far', 152.7, 233.2, -10, 207.4, 0.56, 292, 1, 230),
    ('horn_1', 'Wall', 154.4, 172.8, -20, 146.2, 0.51, 159, 4, 317), ('horn_3', 'Foot', 154.5, 92.8, -9, 18, 0.86, 74, 21, 109),
    ('horn_4', 'Heap', 154.8, 90.6, -1.5, 2.9, 1.28, 42, 30, 205), ('horn_1', 'Far', 157, 236.3, -10, 206.5, 0.49, 77, 1, 17),
    ('flat_1', 'Heap', 157.1, 90.1, -1.5, 4.1, 1.04, 9, 40, 247), ('horn_4', 'Foot', 157.8, 91.5, -9, 17.1, 0.76, 32, 14, 98),
    ('horn_4', 'Far', 158.6, 215.5, -10, 193, 0.44, 308, 2, 31), ('flat_4', 'Heap', 159.2, 87.3, -1.5, 4.2, 0.9, 302, 50, 173),
    ('block_1', 'Wall', 159.7, 183.9, -20, 167.8, 0.48, 359, 5, 180), ('flat_1', 'Front', 160.5, 98.3, -15, 37.6, 0.6, 108, 13, 83),
    ('horn_1', 'Foot', 161, 92.1, -9, 21.5, 0.63, 159, 18, 38), ('horn_3', 'Far', 162.1, 230.5, -10, 211.5, 0.47, 51, 1, 155),
    ('horn_3', 'Heap', 162.4, 86.8, -1.5, 3, 0.85, 141, 27, 22), ('horn_2', 'Front', 162.9, 100.5, -15, 34, 0.67, 146, 9, 105),
    ('block_1', 'Foot', 163.4, 92.6, -9, 16.3, 0.61, 192, 20, 7), ('block_1', 'Heap', 163.5, 90.3, -1.5, 3.1, 0.89, 163, 40, 134),
    ('horn_2', 'Wall', 163.9, 144.9, -20, 68, 0.7, 335, 9, 100), ('horn_3', 'Wall', 164.7, 185.3, -20, 187.9, 0.43, 203, 1, 113),
    ('horn_1', 'Far', 165.3, 212.5, -10, 210.7, 0.49, 234, 0, 124), ('horn_1', 'Wall', 165.8, 146.6, -20, 76.5, 0.66, 330, 4, 88),
    ('horn_4', 'Front', 165.8, 103.9, -15, 37.8, 0.72, 210, 9, 96), ('flat_1', 'Heap', 166, 88, -1.5, 3.2, 0.84, 303, 45, 59),
    ('horn_2', 'Foot', 166.6, 95.7, -9, 17.8, 0.8, 342, 10, 147), ('horn_4', 'Wall', 167, 194, -20, 154.8, 0.42, 75, 5, 24),
    ('horn_2', 'Far', 167.2, 229.3, -10, 239, 0.61, 302, 3, 7), ('horn_1', 'Front', 167.3, 102.4, -15, 38, 0.89, 100, 8, 104),
    ('horn_4', 'Foot', 167.7, 93.1, -9, 16.5, 0.94, 202, 14, 48), ('block_1', 'Wall', 168.6, 138.7, -20, 68.2, 0.66, 191, 9, 74),
    ('horn_4', 'Heap', 169.7, 88.8, -1.5, 4.3, 1.29, 290, 20, 205), ('block_1', 'Foot', 171, 91.8, -9, 20.8, 0.66, 196, 13, 137),
    ('horn_2', 'Front', 171.3, 114.8, -8, 20.4, 0.98, 35, 11, 234), ('block_1', 'Wall', 172.1, 186.7, -20, 204.8, 0.46, 243, 2, 143),
    ('block_1', 'Far', 172.1, 236.1, -10, 236.8, 0.5, 170, 4, 180), ('horn_3', 'Heap', 172.2, 87.1, -1.5, 4.8, 0.96, 194, 25, 280),
    ('horn_3', 'Far', 173.3, 217.6, -10, 228.5, 0.49, 303, 2, 281), ('horn_4', 'Front', 173.4, 111.6, -8, 21.8, 0.93, 9, 6, 299),
    ('flat_1', 'Heap', 173.5, 86.8, -1.5, 3, 0.97, 169, 10, 74), ('horn_1', 'Foot', 174.2, 93.6, -9, 16, 0.61, 349, 17, 30),
    ('flat_4', 'Heap', 175.7, 87.7, -1.5, 4.5, 1.28, 108, 19, 225), ('horn_3', 'Wall', 175.8, 175.5, -20, 144.6, 0.56, 4, 2, 148),
    ('block_1', 'Front', 176.2, 112.3, -8, 19.9, 0.9, 17, 5, 269), ('horn_4', 'Far', 176.6, 229, -10, 241, 0.52, 332, 4, 280),
    ('horn_2', 'Foot', 176.8, 90.6, -9, 20.4, 0.67, 335, 16, 96), ('horn_3', 'Heap', 178.3, 89.4, -1.5, 3, 1.15, 274, 49, 28),
    ('horn_2', 'Front', 179.1, 118.5, -8, 20.2, 0.8, 309, 11, 269), ('horn_2', 'Front', 179.4, 98.4, -6, 24.8, 0.76, 242, 14, 247),
    ('horn_4', 'Far', 179.7, 221.5, -10, 200.1, 0.56, 173, 2, 214), ('horn_4', 'Heap', 179.8, 88.5, -1.5, 4.4, 1.05, 274, 36, 266),
    ('horn_2', 'Wall', 180.4, 177, -20, 186.3, 0.57, 47, 3, 68), ('block_1', 'Foot', 181, 92.8, -9, 17.8, 0.65, 156, 23, 78),
    ('flat_4', 'Heap', 182.2, 89, -1.5, 3.1, 1.05, 348, 33, 99), ('horn_2', 'Far', 183.1, 236.9, -10, 174.9, 0.51, 232, 1, 222),
    ('horn_4', 'Front', 183.2, 97.5, -6, 29.9, 0.78, 244, 9, 259), ('horn_1', 'Wall', 183.7, 194.5, -20, 159.7, 0.61, 213, 5, 77),
    ('horn_4', 'Wall', 183.8, 135.9, -8, 53.5, 0.74, 210, 4, 270), ('horn_4', 'Foot', 183.8, 92.5, -9, 17.8, 0.61, 94, 21, 68),
    ('block_1', 'Front', 185.2, 98.6, -6, 27.3, 0.66, 277, 9, 280), ('horn_2', 'Wall', 186.7, 131.7, -8, 52.3, 0.61, 215, 3, 309),
    ('horn_1', 'Foot', 186.9, 94.1, -9, 14.2, 0.73, 128, 19, 49), ('block_1', 'Heap', 187.1, 89, -1.5, 4.5, 1.13, 344, 25, 291),
    ('flat_1', 'Foot', 187.5, 94.3, -9, 19.8, 0.88, 316, 8, 45), ('horn_2', 'Far', 187.5, 223.9, -10, 181.6, 0.54, 311, 1, 138),
    ('block_1', 'Wall', 187.6, 173.1, -20, 155.6, 0.45, 159, 0, 359), ('block_1', 'Far', 188, 235.1, -10, 192.1, 0.55, 41, 3, 248),
    ('horn_1', 'Front', 189.1, 99, -6, 31.8, 0.79, 236, 15, 318), ('horn_3', 'Heap', 189.4, 88.9, -1.5, 3.3, 1.1, 155, 30, 349),
    ('block_1', 'Wall', 189.7, 128.9, -8, 55.4, 0.71, 265, 8, 251), ('horn_4', 'Heap', 190.2, 88.7, -1.5, 3.8, 0.93, 335, 37, 112),
    ('horn_4', 'Far', 192.1, 280.1, -10, 222.7, 0.54, 135, 2, 15), ('horn_3', 'Wall', 193.2, 174.3, -20, 174.9, 0.54, 87, 3, 139),
    ('horn_1', 'Far', 193.9, 264.4, -10, 200.4, 0.53, 187, 3, 184), ('horn_1', 'Far', 198.6, 274.4, -10, 215, 0.55, 214, 4, 55),
    ('horn_3', 'Far', 200.5, 254.5, -10, 191.1, 0.48, 55, 4, 130), ('block_1', 'Far', 201.3, 269, -10, 205.2, 0.53, 199, 0, 349),
    ('horn_3', 'Wall', 202.6, 134.1, -6, 54.1, 0.65, 45, 3, 129), ('horn_2', 'Wall', 205.4, 132.5, -6, 68.3, 0.66, 53, 5, 110),
    ('block_1', 'Wall', 208.8, 141, -6, 60.2, 0.7, 284, 2, 129), ('block_1', 'Far', 210.3, 215.6, -10, 145.6, 0.48, 138, 0, 318),
    ('horn_3', 'Wall', 212.4, 136.2, -6, 59.7, 0.8, 38, 3, 103), ('horn_3', 'Far', 213.4, 244.5, -10, 269.5, 0.59, 234, 4, 299),
    ('horn_2', 'Far', 215.8, 233.2, -10, 242, 0.47, 219, 2, 68), ('horn_1', 'Far', 217.9, 241.7, -10, 263.6, 0.6, 256, 1, 291),
    ('horn_2', 'Far', 222.4, 230.7, -10, 249.5, 0.5, 232, 0, 200), ('horn_3', 'Far', 223.2, 215.7, -10, 215.5, 0.5, 196, 1, 254),
    ('horn_3', 'Far', 227.8, 229, -10, 199.9, 0.53, 20, 3, 350), ('block_1', 'Far', 230.1, 255.8, -10, 221.6, 0.46, 101, 3, 146),
    ('horn_1', 'Far', 232.3, 273.2, -10, 251.8, 0.51, 334, 4, 79), ('horn_4', 'Far', 237.5, 255.9, -10, 224.1, 0.49, 220, 1, 305),
    ('horn_2', 'Far', 237.8, 271.1, -10, 229.2, 0.57, 168, 2, 32), ('horn_3', 'Wall', 240.1, 145.4, -6, 53.4, 0.8, 259, 6, 327),
    ('block_1', 'Front', 240.3, 104, -3, 17.9, 0.94, 323, 8, 335), ('horn_3', 'Front', 241.7, 104.9, -3, 23.4, 0.89, 299, 6, 292),
    ('horn_4', 'Far', 242.1, 240.3, -10, 212.7, 0.57, 71, 3, 155), ('horn_2', 'Wall', 243.2, 135.4, -6, 59.8, 0.7, 141, 5, 8),
    ('horn_4', 'Front', 244, 111.4, -3, 15.4, 0.98, 360, 6, 297), ('horn_3', 'Far', 245.4, 221.7, -10, 152, 0.6, 107, 3, 331),
    ('horn_1', 'Front', 246.2, 103.9, -3, 22.6, 0.85, 12, 9, 9), ('horn_4', 'Wall', 246.7, 135.6, -6, 48.6, 0.68, 169, 5, 355),
    ('horn_4', 'Wall', 250.3, 132.4, -6, 54.4, 0.8, 65, 2, 308), ('block_1', 'Far', 251.7, 230.6, -10, 183, 0.58, 84, 3, 32),
    ('horn_4', 'Far', 259.1, 217.9, -10, 199.5, 0.59, 102, 3, 80), ('horn_1', 'Far', 262.2, 239.8, -10, 229.4, 0.61, 237, 1, 75),
    ('horn_3', 'Far', 266.9, 235, -10, 215.1, 0.55, 187, 3, 327), ('horn_2', 'Far', 267.8, 247.8, -10, 239.1, 0.5, 93, 1, 224),
    ('block_1', 'Far', 274, 281.5, -10, 262.3, 0.52, 252, 0, 141), ('horn_4', 'Wall', 275.5, 132.8, -6, 56.3, 0.85, 215, 3, 30),
    ('block_1', 'Far', 277.3, 298.8, -10, 279.8, 0.58, 130, 1, 147), ('horn_3', 'Foot', 277.8, 95.6, -2, 7.6, 0.76, 122, 23, 6),
    ('flat_1', 'Front', 278.2, 108, -3, 22.7, 0.76, 301, 12, 27), ('horn_1', 'Wall', 279.5, 140.5, -6, 75.1, 0.74, 117, 4, 344),
    ('horn_1', 'Far', 280, 245.2, -10, 252.2, 0.49, 305, 1, 259), ('block_1', 'Front', 281.1, 108.1, -3, 26.1, 0.67, 21, 8, 42),
    ('horn_2', 'Wall', 282.2, 135.4, -6, 61.5, 0.83, 27, 2, 37), ('horn_4', 'Foot', 282.6, 95.2, -2, 8, 0.97, 148, 21, 18),
    ('horn_2', 'Front', 285.4, 100.6, -3, 17.2, 0.76, 284, 7, 43), ('horn_4', 'Wall', 286, 135.1, -6, 54.3, 0.64, 129, 5, 0),
    ('horn_1', 'Foot', 286.5, 96.3, -2, 8.1, 0.98, 230, 16, 59), ('horn_4', 'Far', 288, 233.2, -10, 169.5, 0.55, 101, 1, 44),
    ('horn_1', 'Wall', 288.7, 137.9, -6, 54, 0.84, 110, 3, 35), ('horn_1', 'Front', 288.8, 100.3, -3, 25.8, 0.8, 35, 14, 51),
    ('horn_3', 'Far', 289.4, 216.2, -10, 144.9, 0.58, 204, 1, 241), ('horn_2', 'Foot', 290.7, 96.5, -2, 9.8, 0.7, 58, 18, 10),
    ('horn_3', 'Wall', 292.1, 131.5, -6, 78.2, 0.85, 9, 5, 54), ('block_1', 'Far', 296.3, 223.5, -10, 168.3, 0.49, 207, 4, 278),
    ('horn_1', 'Far', 297.6, 231.3, -10, 211.7, 0.55, 103, 3, 103), ('horn_1', 'Far', 302.6, 253.9, -10, 194.6, 0.43, 25, 2, 162),
    ('horn_2', 'Far', 302.9, 265.8, -10, 216.3, 0.53, 72, 2, 79), ('horn_4', 'Far', 307.1, 273.9, -10, 217.3, 0.52, 344, 1, 250),
    ('horn_3', 'Far', 310.2, 262.6, -10, 211.1, 0.47, 178, 2, 8), ('block_1', 'Far', 316.9, 261.1, -10, 237.2, 0.46, 0, 2, 142),
    ('block_1', 'Far', 318.3, 233.2, -10, 258.8, 0.55, 312, 2, 100), ('horn_2', 'Far', 322, 229.5, -10, 261.2, 0.56, 163, 1, 284),
    ('horn_2', 'Far', 323.7, 221.2, -10, 226.3, 0.43, 296, 4, 249), ('horn_1', 'Far', 326.9, 237.4, -10, 226.3, 0.51, 323, 4, 8),
    ('horn_3', 'Far', 330.1, 222.6, -10, 189.7, 0.48, 258, 3, 247), ('horn_4', 'Wall', 331, 134.9, -6, 63.4, 0.87, 170, 5, 52),
    ('horn_4', 'Front', 331, 107, -3, 26.2, 0.88, 107, 7, 87), ('block_1', 'Front', 333.1, 115.8, -3, 26.7, 0.88, 258, 12, 69),
    ('block_1', 'Wall', 333.5, 143.6, -6, 62.4, 0.61, 173, 6, 97), ('horn_3', 'Front', 334.8, 113.3, -3, 27.4, 0.78, 172, 8, 75),
    ('horn_2', 'Wall', 336.8, 134.2, -6, 61.3, 0.82, 214, 2, 56), ('flat_1', 'Front', 336.9, 109.6, -3, 21.2, 0.78, 350, 6, 97),
    ('horn_4', 'Wall', 339.8, 141.3, -6, 65.9, 0.88, 198, 6, 44), ('horn_4', 'Far', 340.8, 216, -10, 178.4, 0.54, 290, 1, 149),
    ('horn_4', 'Far', 342.4, 230.4, -10, 192.5, 0.54, 173, 3, 22), ('horn_2', 'Far', 343.6, 214.8, -10, 145.3, 0.46, 117, 1, 185),
    ('block_1', 'Far', 351, 345, -10, 212, 0.6, 40, 1, 0), ('horn_2', 'Far', 358.4, 344.7, -10, 243.8, 0.49, 195, 0, 21),
    ('horn_4', 'Far', 359.5, 333.4, -10, 254, 0.42, 229, 3, 202),
)
# Moves rocks of the exported scene away from the centre: place in the list -> module, location in the export, distance, in cm.
# They reached into the circle of the player or in front of the camera (check_rings). The small ones stand up to 90 cm farther than they must, so they make no line.
MOVED_ROCKS = {
    9: ('flat_3', (8717, -1081), 181), 18: ('flat_3', (8538, 34), 253), 19: ('flat_1', (-4650, -7166), 60), 1000: ('flat_2', (-8771, 1547), 263),
    1002: ('flat_3', (-8458, 1491), 34), 1009: ('flat_2', (-7415, 3735), 530), 1013: ('flat_4', (-6915, 4751), 870), 1275: ('block_1', (1762, 8535), 6),
    1276: ('block_1', (2910, 8201), 5), 1377: ('flat_3', (3067, 7759), 89), 1418: ('rubble_1', (6899, -5328), 40), 1430: ('flat_2', (6704, -5170), 14),
    1492: ('block_1', (-5294, 6710), 34), 1647: ('flat_3', (-4357, 7239), 202), 1649: ('flat_1', (-4048, 7110), 215), 1656: ('flat_1', (-4067, 7193), 204),
    1660: ('flat_3', (-3845, 7139), 205), 1664: ('flat_2', (-4831, 6913), 76), 1665: ('flat_3', (-4704, 6914), 204), 1666: ('flat_2', (-4624, 6991), 219),
    1667: ('flat_1', (-4387, 6999), 86), 1671: ('flat_1', (-4556, 6902), 204), 1674: ('flat_2', (-4319, 7170), 177), 1675: ('flat_1', (-4881, 6649), 206),
    1680: ('flat_3', (-3773, 7277), 263), 1693: ('flat_2', (7632, -3013), 213), 1695: ('block_1', (7516, -3372), 219), 1699: ('flat_2', (7945, -2749), 149),
    1706: ('flat_2', (7770, -3217), 49), 1730: ('flat_1', (8246, -1014), 205), 1737: ('flat_1', (8336, 290), 93), 1738: ('block_1', (8370, 70), 182),
    1742: ('horn_4', (8190, -683), 205), 1744: ('block_1', (8178, -170), 204), 1771: ('block_1', (-2847, -7686), 134), 1788: ('flat_1', (-2989, -7620), 205),
    1823: ('flat_3', (-8471, -1959), 75), 1873: ('flat_3', (-8403, -1798), 208), 1882: ('flat_1', (-7531, -3214), 204), 1884: ('flat_3', (-7442, -3365), 245),
    1887: ('flat_1', (-7450, -3232), 204), 1890: ('flat_3', (-7536, -3521), 207), 1896: ('horn_4', (-7402, -3798), 71), 1907: ('flat_1', (-7922, -2676), 175),
    1908: ('flat_3', (-7923, -3036), 39), 1917: ('block_1', (-7499, -3512), 205), 1930: ('flat_2', (-7975, -2571), 87), 1936: ('horn_4', (-7536, -3226), 233),
    1951: ('flat_1', (-8117, -945), 211), 1952: ('flat_4', (-8086, -1316), 208), 1954: ('flat_3', (-8303, -1031), 84), 1958: ('block_1', (-8103, -893), 211),
    1964: ('flat_4', (-8292, -1308), 55), 1969: ('flat_4', (-8346, -1045), 14), 1976: ('flat_1', (-8247, -1227), 66), 1981: ('flat_3', (3837, 7384), 412),
    1982: ('flat_3', (6164, 6354), 220), 1988: ('flat_3', (8084, 2663), 589), 1995: ('flat_2', (8639, -98), 317), 3805: ('block_1', (-8041, 1710), 104),
    3806: ('flat_1', (-8144, 1464), 106), 3808: ('flat_4', (-8056, 1813), 74), 3810: ('block_1', (-8053, 1679), 118), 3811: ('block_1', (-8046, 2009), 126),
    3812: ('flat_1', (-7939, 1853), 205), 3822: ('flat_1', (-7892, 2468), 108), 3825: ('flat_4', (-7754, 2390), 249), 3826: ('flat_1', (-7874, 2567), 95),
    3828: ('flat_4', (-7791, 2432), 152), 3832: ('flat_4', (-7656, 2633), 310), 3835: ('block_1', (-7659, 2574), 319), 3836: ('flat_4', (-7774, 2746), 107),
    3837: ('block_1', (-7604, 2655), 328), 3838: ('flat_3', (-7884, 2871), 87), 3839: ('flat_1', (-7798, 2877), 66), 3840: ('flat_4', (-7717, 2946), 79),
    3842: ('block_1', (-7650, 3075), 84), 3843: ('flat_3', (-7939, 3267), 186), 3844: ('flat_4', (-7695, 3346), 205), 3845: ('flat_4', (-7443, 3237), 270),
    3846: ('block_1', (-7592, 3353), 96), 3847: ('block_1', (-7602, 3137), 137), 3848: ('flat_4', (-7409, 3290), 233), 3849: ('flat_4', (-7379, 3233), 293),
    3850: ('flat_2', (-7603, 3446), 135), 3851: ('flat_4', (-7192, 3361), 406), 3852: ('flat_1', (-7254, 3240), 444), 3853: ('flat_4', (-7426, 3335), 285),
    3854: ('horn_4', (-7497, 3485), 60), 3855: ('block_1', (-7367, 3436), 250), 3856: ('flat_2', (-7460, 3598), 202), 3857: ('block_1', (-7133, 3465), 464),
    3858: ('horn_4', (-7351, 3675), 163), 3859: ('block_1', (-7264, 3757), 249), 3860: ('block_1', (-7012, 3665), 430), 3861: ('flat_4', (-7195, 3745), 290),
    3862: ('flat_1', (-7159, 3510), 416), 3863: ('flat_2', (-7315, 3768), 185), 3864: ('block_1', (-7110, 3683), 387), 3865: ('horn_4', (-7303, 3873), 94),
    3866: ('flat_1', (-7026, 3742), 456), 3867: ('flat_1', (-6861, 3822), 487), 3868: ('flat_3', (-7273, 3999), 184), 3869: ('flat_1', (-6859, 3923), 428),
    3870: ('flat_4', (-6952, 3893), 354), 3871: ('flat_4', (-7144, 4073), 172), 3872: ('flat_1', (-6902, 4070), 408), 3873: ('block_1', (-6789, 3885), 541),
    3874: ('block_1', (-6738, 4057), 489), 3875: ('flat_4', (-7076, 4129), 201), 3876: ('flat_2', (-7045, 4218), 187), 3877: ('block_1', (-6972, 4281), 177),
    3878: ('flat_4', (-6743, 4384), 314), 3879: ('block_1', (-6913, 4339), 231), 3880: ('block_1', (-6736, 4387), 323), 3881: ('block_1', (-6921, 4439), 134),
    3882: ('block_1', (-6759, 4355), 321), 3883: ('flat_4', (-6694, 4185), 480), 3884: ('flat_2', (-6867, 4499), 226), 3885: ('flat_4', (-6533, 4427), 496),
    3886: ('flat_1', (-6549, 4279), 563), 3888: ('block_1', (-6779, 4537), 229), 3889: ('block_1', (-6504, 4383), 548), 3890: ('flat_4', (-6728, 4309), 402),
    3891: ('flat_1', (-6592, 4549), 392), 3892: ('flat_2', (-6807, 4684), 202), 3893: ('flat_1', (-6497, 4632), 434), 3894: ('block_1', (-6327, 4575), 518),
    3895: ('block_1', (-6604, 4401), 453), 3896: ('horn_4', (-6632, 4690), 275), 3897: ('flat_1', (-6599, 4481), 496), 3898: ('flat_1', (-6583, 4505), 424),
    3899: ('flat_1', (-6618, 4529), 355), 3900: ('flat_1', (-6343, 4670), 507), 3901: ('flat_2', (-6685, 4844), 184), 3902: ('flat_1', (-6517, 4769), 357),
    3903: ('flat_1', (-6480, 4605), 434), 3904: ('flat_1', (-6521, 4628), 381), 3905: ('flat_4', (-6433, 4511), 482), 3906: ('flat_1', (-6657, 4964), 185),
    3907: ('flat_4', (-6239, 4883), 405), 3908: ('block_1', (-6530, 5047), 206), 3909: ('block_1', (-6288, 4973), 298), 3910: ('block_1', (-6344, 4690), 502),
    3911: ('flat_4', (-6255, 4704), 593), 3912: ('block_1', (-6458, 4758), 306), 3913: ('horn_4', (-6434, 5128), 176), 3914: ('block_1', (-6205, 4948), 441),
    3915: ('flat_1', (-6244, 5179), 253), 3916: ('flat_4', (-6415, 4991), 222), 3917: ('flat_2', (-6519, 5374), 184), 3918: ('flat_4', (-6272, 5027), 309),
    3920: ('flat_1', (-6303, 5415), 99), 3921: ('block_1', (-6118, 5416), 243), 3922: ('flat_1', (-6217, 5379), 91),
}
# Where the camera goes: no rock may be there. With the player's back at the boundary the lock-on camera is 81.8 m from the centre at a height of 2.1 m.
# The free camera is 79.9 m away at 0.1 to 1.6 m and climbs to 5.7 m at 76.7 m. Measured in PIE
# with '75back', the widest view before Q-119 (2026-12-27). The saved view is closer: its lock-on camera is 79.0 m from the centre (2026-12-28).
CAMERA_RADIUS = 8300.0
CAMERA_HEIGHTS = (10.0, 600.0)
# The small things stand this far above the plane, about the mean height of the sand.
SCATTER_LIFT = 1.2
SCATTER_CULL = {'Stone': 4500, 'Tuft': 9000, 'Twig': 0}
# Blender's watts to candelas is 1/(4 pi). The rest is by eye against the Blender picture (docs in the shared folder, unreal/README.md).
LIGHT_SCALE = {'Rake': 0.8, 'Flood': 0.8, 'Deep': 0.8}
SUN_SCALE = 0.5
# Lights for the rocks of EXTRA_ROCKS, in the form of the lights of the exported scene. They graze the high cliffs from both sides, for the world only.
EXTRA_LIGHTS = (
    {'name': 'Rake.Ring', 'type': 'SPOT', 'pos': (-3520.0, 6620.0, 12500.0), 'dir': (-0.894, -0.041, -0.446), 'energy': 800000.0, 'color': (1.0, 0.84, 0.66), 'angle': 46.0, 'soft': 3.0, 'cloud': 0.0},
    {'name': 'Rake.Ring.001', 'type': 'SPOT', 'pos': (-5570.0, -5020.0, 11500.0), 'dir': (-0.856, 0.304, -0.417), 'energy': 480000.0, 'color': (1.0, 0.84, 0.66), 'angle': 42.0, 'soft': 3.0, 'cloud': 0.0},
)
# What a cloud pattern too coarse to see leaves of the light.
COARSE_CLOUD = 0.66
FOG_DENSITY = 0.95
EXPOSURE = 0.98
# The color grade: only the shade turns a little cooler. The lit sand, the fire and the eyes keep their colors (spec Q-047).
SHADE_BELOW = 0.15
SHADE_GAIN = unreal.Vector4(0.95, 1.0, 1.12, 1.0)
# Lights only the characters get, from the sides and below: direction, intensity in lux. No specular: the wet parts of the dragon's skin would sparkle.
# FillBelow makes up for the light that the dark floor no longer throws back at them (spec Q-047).
FILL_COLOR = unreal.Color(r=255, g=232, b=214)
FILL_LIGHTS = (('FillLeft', (-1.0, 1.0, -0.35), 0.5), ('FillRight', (-1.0, -1.0, -0.35), 0.5), ('FillBack', (1.0, 0.2, -0.2), 0.4), ('FillBelow', (0.1, -1.0, 0.6), 0.6))
# Draws the edges of the knight's armor and sword: the specular of FillLeft alone, on the channel of the sun pools, which the dragon does not get.
KNIGHT_EDGE = ('KnightEdge', (-1.0, 1.0, -0.35), 0.5)
KNIGHT_EDGE_SPECULAR = 0.3


def spawn(actor_class, label, location=ORIGIN, rotation=unreal.Rotator()):
    actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(actor_class, location, rotation)
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    return actor


def channels(*enabled):
    value = unreal.LightingChannels()
    for index in range(3):
        value.set_editor_property('channel%d' % index, index in enabled)
    return value


def color(rgb):
    return unreal.MathLibrary.conv_linear_color_to_color(unreal.LinearColor(*rgb, 1.0), True)


def add_component(actor, component_class, name):
    subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    parameters = unreal.AddNewSubobjectParams()
    parameters.set_editor_property('parent_handle', subobjects.k2_gather_subobject_data_for_instance(actor)[0])
    parameters.set_editor_property('new_class', component_class)
    handle, _ = subobjects.add_new_subobject(parameters)
    subobjects.rename_subobject(handle, unreal.Text(name))
    return unreal.SubobjectDataBlueprintFunctionLibrary.get_object(subobjects.k2_find_subobject_data_from_handle(handle))


def group_actor(label):
    actor = spawn(unreal.Actor, label)
    if not actor.root_component:
        add_component(actor, unreal.SceneComponent, 'Root')
    actor.set_actor_location(ORIGIN, False, True)
    return actor


def transform(location, quaternion, scale):
    return unreal.Transform(location=unreal.Vector(*map(float, location)), rotation=unreal.Quat(*map(float, quaternion)).rotator(), scale=unreal.Vector(*map(float, scale)))


def stop_projectiles(component):
    """The rock is hit by the sweep of a boss projectile, which asks for world objects. Characters and the camera pass: the boundary stops the characters first."""
    component.set_collision_profile_name('Custom')
    component.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
    component.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_STATIC)
    component.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)


def add_instances(actor, name, mesh, material, transforms, values=None, cull=0, solid=False, **properties):
    component = add_component(actor, unreal.InstancedStaticMeshComponent, name)
    component.set_editor_properties(properties)
    component.set_editor_property('mobility', unreal.ComponentMobility.STATIC)
    component.set_static_mesh(unreal.load_asset(ASSETS['mesh_path'](mesh)))
    component.set_material(0, unreal.load_asset(ASSETS['material_path'](material)))
    component.set_editor_property('can_ever_affect_navigation', False)
    component.set_editor_property('lighting_channels', channels(0, 1))
    if solid:
        stop_projectiles(component)
    else:
        component.set_collision_profile_name('NoCollision')
    if values:
        component.set_editor_property('num_custom_data_floats', len(values[0]))
    if cull:
        component.set_editor_property('instance_start_cull_distance', int(cull * 0.8))
        component.set_editor_property('instance_end_cull_distance', cull)
    component.add_instances(transforms, False, False)
    for index, row in enumerate(values or ()):
        for channel, value in enumerate(row):
            component.set_custom_data_value(index, channel, value, False)
    return len(transforms)


def standing(module, group, azimuth, distance, bottom, height, width, yaw, lean, lean_azimuth):
    """A row of the exported scene: (module, group, location in cm from the centre, quaternion (x, y, z, w), scale of the 20 m mesh, height in m, how bare it is from 0 to 1)."""
    around, half_lean, half_yaw, toward = (math.radians(angle) for angle in (azimuth, lean / 2, yaw / 2, lean_azimuth))
    turn = unreal.Quat(0.0, 0.0, math.sin(half_yaw), math.cos(half_yaw))
    tip = unreal.Quat(-math.sin(toward) * math.sin(half_lean), math.cos(toward) * math.sin(half_lean), 0.0, math.cos(half_lean))
    rotation = unreal.MathLibrary.multiply_quat_quat(tip, turn)
    location = (100.0 * distance * math.cos(around), 100.0 * distance * math.sin(around), 100.0 * bottom)
    return [module, group, location, (rotation.x, rotation.y, rotation.z, rotation.w), (width * height / 20, width * height / 20, height / 20), height, 0.0]


def vertex_cells(module, size=125.0):
    """The vertices of a module in cubes of the given size in cm: (middle, radius, vertices)."""
    description = unreal.load_asset(ASSETS['mesh_path']('SM_' + module)).get_static_mesh_description(0)
    cells = {}
    for number in range(description.get_vertex_count()):
        vertex = description.get_vertex_position(unreal.VertexID(number))
        cells.setdefault((vertex.x // size, vertex.y // size, vertex.z // size), []).append(vertex)
    return [(unreal.Vector(*((side + 0.5) * size for side in cell)), size * math.sqrt(0.75), vertices) for cell, vertices in cells.items()]


def reach_into(place, cells, radius, low, high):
    """How far in cm the rock reaches into the circle, between the two heights. 0 when it does not."""
    deepest = 0.0
    scale = max(place.scale3d.to_tuple())
    for middle, around, vertices in cells:
        point = place.transform_location(middle)
        if math.hypot(point.x, point.y) - around * scale > radius or point.z + around * scale < low or point.z - around * scale > high:
            continue
        for point in map(place.transform_location, vertices):
            if low < point.z < high:
                deepest = max(deepest, radius - math.hypot(point.x, point.y))
    return deepest


def check_rings(rocks):
    """No rock reaches into the circle the player walks in, or stands where the camera goes."""
    circles = (('the circle of the player', unreal.load_asset(BOUNDARY_SETTINGS).get_editor_property('radius'), 0.0, math.inf), ('the way of the camera', CAMERA_RADIUS, *CAMERA_HEIGHTS))
    cells = {}
    faults = []
    for index, rock in enumerate(rocks):
        module, place = rock[0], transform(*rock[2:5])
        bounds = unreal.load_asset(ASSETS['mesh_path']('SM_' + module)).get_bounds()
        middle = place.transform_location(bounds.origin)
        if math.hypot(middle.x, middle.y) - bounds.sphere_radius * max(rock[4]) > max(circle[1] for circle in circles):
            continue
        if module not in cells:
            cells[module] = vertex_cells(module)
        for name, *circle in circles:
            depth = reach_into(place, cells[module], *circle)
            if depth > 0.0:
                faults.append('rock %d (%s) reaches %.0f cm into %s' % (index, module, depth, name))
    if faults:
        raise RuntimeError('%d faults: %s' % (len(faults), '; '.join(faults[:20])))


def all_rocks(scene):
    """The rocks of the exported scene with the moves, then EXTRA_ROCKS. The second value is the number of the exported ones."""
    rocks = [list(rock) for rock in scene['rocks']]
    for index, (module, place, distance) in MOVED_ROCKS.items():
        x, y, z = rocks[index][2]
        if rocks[index][0] != module or math.dist((x, y), place) > 1.0:
            raise RuntimeError('rock %d is now %s at %s: the export changed, look for the rock to move again' % (index, rocks[index][0], rocks[index][2]))
        farther = 1.0 + distance / math.hypot(x, y)
        rocks[index][2] = [x * farther, y * farther, z]
    exported = len(rocks)
    return rocks + [standing(*rock) for rock in EXTRA_ROCKS], exported


def mark_of(rocks):
    """Changes with any rock. The drifts are made for one set of rocks."""
    return hashlib.md5(repr([(rock[0], rock[1], [round(value, 3) for part in rock[2:5] for value in part]) for rock in rocks]).encode()).hexdigest()


def place_rocks(scene):
    rocks, exported = all_rocks(scene)
    check_rings(rocks)
    actor = group_actor('Rocks')
    # The tone of each rock from 0 to 1. A rock of EXTRA_ROCKS takes it from its own row, so a new or removed row changes no other rock.
    rng = random.Random(5)
    counts = {}
    for group in ('Near', 'Far', 'Pebble'):
        for module in scene['modules']:
            chosen = [(index, rock) for index, rock in enumerate(rocks) if rock[0] == module and (rock[1] if rock[1] in ('Far', 'Pebble') else 'Near') == group]
            if chosen:
                tones = [(rng if index < exported else random.Random(repr(EXTRA_ROCKS[index - exported]))).random() for index, _ in chosen]
                counts[group + '_' + module] = add_instances(
                    actor, group + '_' + module, 'SM_' + module, ASSETS['asset_name']('MI_' + module), [transform(*rock[2:5]) for _, rock in chosen],
                    [(rock[5], rock[6], tone) for (_, rock), tone in zip(chosen, tones)], solid=group == 'Near')
    return counts


def place_scatter(scene):
    actor = group_actor('Scatter')
    counts = {}
    for name in scene['scatter']:
        with open(ASSETS['EXPORT'] + name + '.json') as file:
            rows = json.load(file)
        kind = name[1:-2]
        material = {'Stone': 'MI_Arena_Stones' if int(name[-1]) < 5 else 'MI_Arena_Rocks', 'Tuft': 'M_Arena_Tuft', 'Twig': 'MI_Arena_Twigs'}[kind]
        # The wind bends the grass (spec Q-117). Its shadow stays still: a moving one would draw the cached shadows of all the lights again.
        still = {'shadow_cache_invalidation_behavior': unreal.ShadowCacheInvalidationBehavior.STATIC} if kind == 'Tuft' else {}
        counts[name] = add_instances(actor, name[1:], 'SM_' + name, material,
                                     [transform((row[0], row[1], row[2] + SCATTER_LIFT), row[3:7], [row[7]] * 3) for row in rows], cull=SCATTER_CULL[kind], **still)
    return counts


def place_drifts(scene):
    """The sand against the rocks and the stones on it (build_arena_drifts.py). They stand where no character comes and have no collision."""
    with open(ASSETS['EXPORT'] + 'drifts.json') as file:
        drifts = json.load(file)
    if drifts['rocks'] != mark_of(all_rocks(scene)[0]):
        raise RuntimeError('the rocks changed: run build_arena_drifts.py first')
    # The floor under the sand stands for it in the light that bounces. The sand is too flat for a shadow that shows.
    place_mesh('DriftSand', ASSETS['mesh_path']('SM_Drifts'), 'M_Arena_Drift', affect_distance_field_lighting=False, affect_dynamic_indirect_lighting=False,
               visible_in_ray_tracing=False, cast_shadow=False)
    actor = group_actor('DriftStones')
    return {kind: add_instances(actor, 'Stone_%d' % kind, 'SM_HStone_%d' % kind, 'MI_Arena_Stones' if kind < 5 else 'MI_Arena_Rocks',
                                [transform(row[0:3], row[3:7], [row[7]] * 3) for row in rows], cull=SCATTER_CULL['Stone'])
            for kind, rows in enumerate(drifts['stones'])}


def place_mesh(label, mesh, material, **properties):
    actor = spawn(unreal.StaticMeshActor, label)
    component = actor.static_mesh_component
    component.set_static_mesh(unreal.load_asset(mesh))
    component.set_material(0, unreal.load_asset(ASSETS['material_path'](material)))
    component.set_collision_profile_name('NoCollision')
    component.set_editor_property('can_ever_affect_navigation', False)
    component.set_editor_property('lighting_channels', channels(0, 1))
    for key, value in properties.items():
        component.set_editor_property(key, value)
    return actor


def place_floor_and_air(scene):
    unlit = {'cast_shadow': False, 'affect_dynamic_indirect_lighting': False, 'visible_in_ray_tracing': False}
    place_mesh('FloorSurface', ASSETS['mesh_path']('SM_Floor'), 'M_Arena_Floor')
    place_mesh('Ground', ASSETS['mesh_path']('SM_Ground'), 'M_Arena_Ground')
    for name, _ in scene['mist']:
        place_mesh(name[3:], ASSETS['mesh_path'](name), ASSETS['asset_name'](name.replace('SM_', 'MI_')), **unlit)
    sky = place_mesh('Sky', '/Engine/BasicShapes/Sphere', 'M_Arena_Sky', affect_distance_field_lighting=False, **unlit)
    sky.set_actor_scale3d(unreal.Vector(4000.0, 4000.0, 4000.0))


def place_sun(light):
    component = spawn(unreal.DirectionalLight, light['name'], unreal.Vector(0.0, 0.0, 3000.0), unreal.MathLibrary.make_rot_from_x(unreal.Vector(*light['dir']))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity': light['energy'] * SUN_SCALE, 'light_color': color(light['color']), 'light_source_angle': light['angle'],
        'lighting_channels': channels(2), 'atmosphere_sun_light': False, 'forward_shading_priority': 1 if light['name'] == 'DragonKey' else 0})


def place_spot(index, light):
    half = math.radians(light['angle'] / 2)
    is_floor_sun = light['name'].startswith('FloorSun')
    intensity = light['energy'] / (4 * math.pi) * LIGHT_SCALE.get(light['name'].split('.')[0], 1.0)
    if 0 < light['cloud'] and not ASSETS['has_cloud'](light):
        intensity *= COARSE_CLOUD
    location = unreal.Vector(*light['pos']) + ORIGIN
    component = spawn(unreal.SpotLight, light['name'], location, unreal.MathLibrary.make_rot_from_x(unreal.Vector(*light['dir']))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity_units': unreal.LightUnits.CANDELAS, 'intensity': intensity, 'light_color': color(light['color']),
        'outer_cone_angle': min(math.degrees(half), 80.0),
        # The inner cone nearest to a spot of Blender with its blend at 1.
        'inner_cone_angle': math.degrees(math.acos(math.cos(half) + 0.707 * (1 - math.cos(half)))),
        'source_radius': light['soft'] * 100.0, 'attenuation_radius': 45000.0 if light['name'].startswith('Deep') else 25000.0,
        'lighting_channels': channels(1) if is_floor_sun else channels(0)})
    if ASSETS['has_cloud'](light):
        component.set_editor_property('light_function_material', unreal.load_asset(ASSETS['material_path'](ASSETS['cloud_name'](index))))
        component.set_editor_property('light_function_fade_distance', 1e6)


def place_fill(name, direction, intensity, properties):
    component = spawn(unreal.DirectionalLight, name, unreal.Vector(0.0, 0.0, 3000.0), unreal.MathLibrary.make_rot_from_x(unreal.Vector(*direction))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity': intensity, 'light_color': FILL_COLOR, 'cast_shadows': False, 'atmosphere_sun_light': False,
        'forward_shading_priority': -1, **properties})


def place_lights(scene):
    for index, light in enumerate((*scene['lights'], *EXTRA_LIGHTS)):
        if light['type'] == 'SUN':
            place_sun(light)
        else:
            place_spot(index, light)
    for name, direction, intensity in FILL_LIGHTS:
        place_fill(name, direction, intensity, {'specular_scale': 0.0, 'lighting_channels': channels(2)})
    place_fill(*KNIGHT_EDGE, {'specular_scale': KNIGHT_EDGE_SPECULAR, 'diffuse_scale': 0.0, 'lighting_channels': channels(1)})
    sky = spawn(unreal.SkyLight, 'SkyLight').light_component
    sky.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'source_type': unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP,
        'cubemap': unreal.load_asset('/Engine/EngineResources/GrayLightTextureCube'), 'intensity': 0.25, 'light_color': color((0.5, 0.76, 1.0)),
        'lower_hemisphere_is_black': False})


def place_fog_and_grade():
    fog = spawn(unreal.ExponentialHeightFog, 'Fog').component
    fog.set_editor_properties({
        'fog_density': 0.0455 * FOG_DENSITY, 'fog_height_falloff': 0.317, 'fog_inscattering_luminance': unreal.LinearColor(0.100, 0.120, 0.150, 1.0), 'fog_max_opacity': 0.94,
        'start_distance': 8000.0, 'fog_cutoff_distance': 150000.0})
    high = unreal.ExponentialHeightFogData()
    high.set_editor_property('fog_density', 0.0273 * FOG_DENSITY)
    high.set_editor_property('fog_height_falloff', 0.001)
    fog.set_editor_property('second_fog_data', high)
    volume = spawn(unreal.PostProcessVolume, 'PostProcess')
    volume.set_editor_property('unbound', True)
    volume.set_editor_property('priority', 10.0)
    settings = volume.get_editor_property('settings')
    for key, value in {'auto_exposure_method': unreal.AutoExposureMethod.AEM_MANUAL, 'auto_exposure_apply_physical_camera_exposure': False, 'auto_exposure_bias': EXPOSURE,
                       'color_correction_shadows_max': SHADE_BELOW, 'color_gain_shadows': SHADE_GAIN}.items():
        settings.set_editor_property('override_' + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property('settings', settings)


def dress():
    scene = ASSETS['scene']()
    counts = {'rocks': sum(place_rocks(scene).values()), 'scatter': sum(place_scatter(scene).values()), 'drift_stones': sum(place_drifts(scene).values()),
              'lights': len(scene['lights']) + len(EXTRA_LIGHTS) + len(FILL_LIGHTS) + 1}
    place_floor_and_air(scene)
    place_lights(scene)
    place_fog_and_grade()
    return counts
