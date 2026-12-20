// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2026 Voltual & CAN

#include "mapgen_glt.h"
#include "voxel.h"
#include "noise.h"
#include "mapnode.h"
#include "map.h"
#include "nodedef.h"
#include "voxelalgorithms.h"
#include "settings.h"
#include "emerge.h"
#include "dungeongen.h"
#include "cavegen.h"
#include "mg_biome.h"
#include "mg_ore.h"
#include "mg_decoration.h"
#include "mg_schematic.h"
#include "porting.h"
#include "filesys.h"
#include "util/numeric.h"
#include <cmath>
#include <algorithm>

static inline s32 floor_div(s32 a, s32 b)
{
	s32 r = a / b;
	s32 rem = a % b;
	if (rem != 0 && ((a < 0) ^ (b < 0)))
		r--;
	return r;
}

MapgenGLTParams::MapgenGLTParams() :
	np_filler_depth (0.0, 1.2, v3f(150.0, 150.0, 150.0), 261, 3, 0.7, 2.0),
	np_zone_select  (0.0, 1.0, v3f(512.0, 512.0, 512.0), 71120, 3, 0.5, 2.0),
	np_cave1        (0.0, 12.0, v3f(61.0, 61.0, 61.0), 52534, 3, 0.5, 2.0),
	np_cave2        (0.0, 12.0, v3f(67.0, 67.0, 67.0), 10325, 3, 0.5, 2.0),
	np_cavern       (0.0, 1.0, v3f(384.0, 128.0, 384.0), 723, 5, 0.63, 2.0),
	np_dungeons     (0.9, 0.5, v3f(500.0, 500.0, 500.0), 0, 2, 0.8, 2.0)
{
}

void MapgenGLTParams::readParams(const Settings *settings)
{
	settings->getS16NoEx("mgglt_layer_height",    layer_height);
	settings->getS16NoEx("mgglt_shell_thickness", shell_thickness);
	settings->getS16NoEx("mgglt_shrink_step",     shrink_step);
	settings->getS16NoEx("mgglt_pillar_spacing",  pillar_spacing);
	settings->getS16NoEx("mgglt_pillar_radius",   pillar_radius);
	settings->getS16NoEx("mgglt_cell_size",       cell_size);

	settings->getFloatNoEx("mgglt_cave_width",         cave_width);
	settings->getS16NoEx("mgglt_large_cave_depth",     large_cave_depth);
	settings->getU16NoEx("mgglt_small_cave_num_min",   small_cave_num_min);
	settings->getU16NoEx("mgglt_small_cave_num_max",   small_cave_num_max);
	settings->getU16NoEx("mgglt_large_cave_num_min",   large_cave_num_min);
	settings->getU16NoEx("mgglt_large_cave_num_max",   large_cave_num_max);
	settings->getFloatNoEx("mgglt_large_cave_flooded", large_cave_flooded);
	settings->getS16NoEx("mgglt_cavern_limit",         cavern_limit);
	settings->getS16NoEx("mgglt_cavern_taper",         cavern_taper);
	settings->getFloatNoEx("mgglt_cavern_threshold",   cavern_threshold);
	settings->getS16NoEx("mgglt_dungeon_ymin",         dungeon_ymin);
	settings->getS16NoEx("mgglt_dungeon_ymax",         dungeon_ymax);

	settings->getNoiseParams("mgglt_np_filler_depth", np_filler_depth);
	settings->getNoiseParams("mgglt_np_zone_select",  np_zone_select);
	settings->getNoiseParams("mgglt_np_cave1",        np_cave1);
	settings->getNoiseParams("mgglt_np_cave2",        np_cave2);
	settings->getNoiseParams("mgglt_np_cavern",       np_cavern);
	settings->getNoiseParams("mgglt_np_dungeons",     np_dungeons);
}

void MapgenGLTParams::writeParams(Settings *settings) const
{
	settings->setS16("mgglt_layer_height",    layer_height);
	settings->setS16("mgglt_shell_thickness", shell_thickness);
	settings->setS16("mgglt_shrink_step",     shrink_step);
	settings->setS16("mgglt_pillar_spacing",  pillar_spacing);
	settings->setS16("mgglt_pillar_radius",   pillar_radius);
	settings->setS16("mgglt_cell_size",       cell_size);

	settings->setFloat("mgglt_cave_width",         cave_width);
	settings->setS16("mgglt_large_cave_depth",     large_cave_depth);
	settings->setU16("mgglt_small_cave_num_min",   small_cave_num_min);
	settings->setU16("mgglt_small_cave_num_max",   small_cave_num_max);
	settings->setU16("mgglt_large_cave_num_min",   large_cave_num_min);
	settings->setU16("mgglt_large_cave_num_max",   large_cave_num_max);
	settings->setFloat("mgglt_large_cave_flooded", large_cave_flooded);
	settings->setS16("mgglt_cavern_limit",         cavern_limit);
	settings->setS16("mgglt_cavern_taper",         cavern_taper);
	settings->setFloat("mgglt_cavern_threshold",   cavern_threshold);
	settings->setS16("mgglt_dungeon_ymin",         dungeon_ymin);
	settings->setS16("mgglt_dungeon_ymax",         dungeon_ymax);

	settings->setNoiseParams("mgglt_np_filler_depth", np_filler_depth);
	settings->setNoiseParams("mgglt_np_zone_select",  np_zone_select);
	settings->setNoiseParams("mgglt_np_cave1",        np_cave1);
	settings->setNoiseParams("mgglt_np_cave2",        np_cave2);
	settings->setNoiseParams("mgglt_np_cavern",       np_cavern);
	settings->setNoiseParams("mgglt_np_dungeons",     np_dungeons);
}

void MapgenGLTParams::setDefaultSettings(Settings *settings)
{
}

MapgenGLT::MapgenGLT(MapgenGLTParams *params, EmergeParams *emerge)
	: MapgenBasic(MAPGEN_GLT, params, emerge)
{
	spflags            = params->spflags;
	layer_height       = params->layer_height;
	shell_thickness    = params->shell_thickness;
	shrink_step        = params->shrink_step;
	pillar_spacing     = params->pillar_spacing;
	pillar_radius      = params->pillar_radius;
	cell_size          = params->cell_size;

	cave_width         = params->cave_width;
	large_cave_depth   = params->large_cave_depth;
	small_cave_num_min = params->small_cave_num_min;
	small_cave_num_max = params->small_cave_num_max;
	large_cave_num_min = params->large_cave_num_min;
	large_cave_num_max = params->large_cave_num_max;
	large_cave_flooded = params->large_cave_flooded;
	cavern_limit       = params->cavern_limit;
	cavern_taper       = params->cavern_taper;
	cavern_threshold   = params->cavern_threshold;
	dungeon_ymin       = params->dungeon_ymin;
	dungeon_ymax       = params->dungeon_ymax;

	noise_filler_depth = new Noise(&params->np_filler_depth, seed, csize.X, csize.Z);
	noise_zone_select  = new Noise(&params->np_zone_select, seed, csize.X, csize.Z);

	MapgenBasic::np_cave1    = params->np_cave1;
	MapgenBasic::np_cave2    = params->np_cave2;
	MapgenBasic::np_cavern   = params->np_cavern;
	MapgenBasic::np_dungeons = params->np_dungeons;

	c_shell_wall   = ndef->getId("mcl_deepslate:deepslate_bricks");
	c_shell_floor  = ndef->getId("mcl_core:stone_smooth");
	c_pillar_core  = ndef->getId("mcl_deepslate:deepslate_reinforced");
	c_pillar_outer = ndef->getId("mcl_deepslate:deepslate_tiles");
	c_bg_wall      = ndef->getId("mcl_core:stonebrick");
	c_bg_window    = ndef->getId("mcl_deepslate:deepslate_tiles");
	c_air          = CONTENT_AIR;

	if (c_shell_wall == CONTENT_IGNORE)   c_shell_wall = c_stone;
	if (c_shell_floor == CONTENT_IGNORE)  c_shell_floor = c_stone;
	if (c_pillar_core == CONTENT_IGNORE)  c_pillar_core = c_stone;
	if (c_pillar_outer == CONTENT_IGNORE) c_pillar_outer = c_stone;
	if (c_bg_wall == CONTENT_IGNORE)      c_bg_wall = c_stone;
	if (c_bg_window == CONTENT_IGNORE)    c_bg_window = c_stone;

	loadSchematics();
}

MapgenGLT::~MapgenGLT()
{
	delete noise_filler_depth;
	delete noise_zone_select;

	for (auto &def : m_schems) {
		delete def.schem;
	}
}

void MapgenGLT::loadSchematics()
{
	struct ConfigItem {
		const char *filename;
		v3s16 size;
		s16 anchor_y;
		bool force_place;
	};

	static const ConfigItem configs[] = {
		{ "glt_street_avenue.mts",               v3s16(32, 45, 96),   22, false },
		{ "glt_train_station.mts",               v3s16(48, 24, 96),   3,  true  },
		{ "glt_waterway_avenue.mts",             v3s16(96, 80, 96),   1,  false },
		{ "glt_housing_complex.mts",             v3s16(128, 96, 128), 1,  false },
		{ "glt_food_production_facility.mts",    v3s16(64, 42, 112),  1,  true  },
		{ "glt_temple.mts",                      v3s16(160, 90, 64),  1,  false },
		{ "glt_comm_tower.mts",                  v3s16(64, 82, 64),   1,  false },
		{ "glt_comm_tower_pillar.mts",           v3s16(56, 82, 56),   1,  false },
		{ "glt_comm_tower_elevator.mts",         v3s16(52, 86, 44),   1,  false },
		{ "glt_inclined_elevator.mts",           v3s16(64, 96, 80),   1,  false },
		{ "glt_stratum_shell_facility.mts",      v3s16(64, 40, 96),   1,  true  },
		{ "glt_great_chasm.mts",                 v3s16(64, 60, 96),   1,  true  },
		{ "glt_ground_power_plant.mts",          v3s16(48, 32, 64),   1,  true  },
		{ "glt_airbase.mts",                     v3s16(64, 45, 96),   1,  false },
		{ "glt_crater_battlefield.mts",          v3s16(96, 60, 96),   1,  true  },
		{ "glt_nuclear_submarine.mts",           v3s16(48, 38, 112),  1,  false },
		{ "glt_city_stratum_base.mts",           v3s16(96, 110, 96),  1,  false },
		{ "glt_pipe_facility.mts",               v3s16(96, 64, 96),   1,  true  },
		{ "glt_refueling_station.mts",           v3s16(64, 72, 64),   1,  false },
		{ "glt_wind_farm.mts",                   v3s16(96, 45, 96),   1,  false },
		{ "glt_moonlit_ruins.mts",               v3s16(64, 72, 64),   1,  false },
		{ "glt_pillar_field_tank.mts",           v3s16(96, 72, 96),   1,  false },
		{ "glt_mysterious_object.mts",           v3s16(48, 45, 48),   1,  false },
		{ "glt_humanoid_weapon.mts",             v3s16(48, 80, 48),   1,  false },
		{ "glt_city_ruins_block.mts",            v3s16(64, 64, 64),   1,  false },
	};

	std::string base_path = porting::getDataPath("builtin" DIR_DELIM "glt_schems" DIR_DELIM);

	for (const auto &cfg : configs) {
		GLTSchematicDef def;
		def.filename = cfg.filename;
		def.size = cfg.size;
		def.anchor_y = cfg.anchor_y;
		def.force_place = cfg.force_place;

		std::string full_path = base_path + cfg.filename;
		auto schem = new Schematic();
		if (schem->loadSchematicFromFile(full_path, ndef)) {
			def.schem = schem;
		} else {
			delete schem;
			def.schem = nullptr;
		}

		m_schems.push_back(def);
	}
}

bool MapgenGLT::isInsidePyramid(s16 layer, s16 x, s16 z) const
{
	if (layer < 0) return true;
	s32 max_dist = (s32)MAX_MAP_GENERATION_LIMIT - (s32)layer * (s32)shrink_step;
	if (max_dist <= 0) return false;
	return (std::abs(x) <= max_dist) && (std::abs(z) <= max_dist);
}

int MapgenGLT::getSpawnLevelAtPoint(v2s16 p)
{
	return 17; // Layer 0 地坪上方 (Y=16 壳层顶面 + 1)
}

void MapgenGLT::makeChunk(BlockMakeData *data)
{
	assert(data->vmanip);
	assert(data->nodedef);

	this->generating = true;
	this->vm   = data->vmanip;
	this->ndef = data->nodedef;

	v3s16 blockpos_min = data->blockpos_min;
	v3s16 blockpos_max = data->blockpos_max;
	node_min = blockpos_min * MAP_BLOCKSIZE;
	node_max = (blockpos_max + v3s16(1, 1, 1)) * MAP_BLOCKSIZE - v3s16(1, 1, 1);
	full_node_min = (blockpos_min - 1) * MAP_BLOCKSIZE;
	full_node_max = (blockpos_max + 2) * MAP_BLOCKSIZE - v3s16(1, 1, 1);

	blockseed = getBlockSeed2(full_node_min, seed);

	s16 stone_surface_max_y = generateTerrain();

	updateHeightmap(node_min, node_max);

	// 地下部分（Y < 0）执行原生 Mineclonia 洞穴与矿物生成
	if (node_min.Y < 0) {
		if (biomegen) {
			biomegen->calcBiomeNoise(node_min);
			if (flags & MG_BIOMES) {
				generateBiomes();
			} else {
				biomegen->getBiomes(heightmap, node_min);
			}
		}

		if (flags & MG_CAVES) {
			generateCavesNoiseIntersection(stone_surface_max_y);
			generateCavesRandomWalk(stone_surface_max_y, large_cave_depth);
		}

		if (flags & MG_ORES)
			m_emerge->oremgr->placeAllOres(this, blockseed, node_min, node_max);

		if (flags & MG_DUNGEONS)
			generateDungeons(stone_surface_max_y);
	}

	updateLiquid(&data->transforming_liquid, full_node_min, full_node_max);

	if (flags & MG_LIGHT) {
		calcLighting(node_min - v3s16(0, 1, 0), node_max + v3s16(0, 1, 0),
			full_node_min, full_node_max);
	}

	this->generating = false;
}

void MapgenGLT::placeMegastructure(s32 cell_x, s16 layer, s32 cell_z, u32 cell_seed)
{
	if (m_schems.empty()) return;

	u32 idx = cell_seed % m_schems.size();
	const auto &def = m_schems[idx];
	if (!def.schem) return;

	v3s16 pos;
	pos.X = cell_x * cell_size;
	pos.Z = cell_z * cell_size;
	pos.Y = layer * layer_height + shell_thickness - def.anchor_y;

	Rotation rot = (Rotation)((cell_seed >> 4) % 4);

	def.schem->blitToVManip(vm, pos, rot, def.force_place);
}

s16 MapgenGLT::generateTerrain()
{
	MapNode n_air(c_air);
	MapNode n_shell_wall(c_shell_wall);
	MapNode n_shell_floor(c_shell_floor);
	MapNode n_pillar_core(c_pillar_core);
	MapNode n_pillar_outer(c_pillar_outer);
	MapNode n_stone(c_stone);

	s16 stone_surface_max_y = -MAX_MAP_GENERATION_LIMIT;
	const v3s32 &em = vm->m_area.getExtent();

	s16 p_rad_sq = pillar_radius * pillar_radius;
	s16 p_inner_sq = (pillar_radius - 2) * (pillar_radius - 2);

	// 1. 结构骨架生成：基盘地壳、通天大柱与金字塔边缘检测
	for (s16 z = node_min.Z; z <= node_max.Z; z++) {
		s32 p_mod_z = std::abs((s32)z % pillar_spacing);
		bool near_pillar_z = (p_mod_z <= pillar_radius || p_mod_z >= pillar_spacing - pillar_radius);

		for (s16 y = node_min.Y - 1; y <= node_max.Y + 1; y++) {
			u32 vi = vm->m_area.index(node_min.X, y, z);

			// Y < 0: 原始岩石圈与矿石层
			if (y < 0) {
				for (s16 x = node_min.X; x <= node_max.X; x++, vi++) {
					if (vm->m_data[vi].getContent() == CONTENT_IGNORE) {
						vm->m_data[vi] = n_stone;
						if (y > stone_surface_max_y) stone_surface_max_y = y;
					}
				}
				continue;
			}

			// 都市空间层：512 格高度模数
			s16 layer = y / layer_height;
			s16 local_y = y % layer_height;
			bool in_shell = (local_y < shell_thickness);

			for (s16 x = node_min.X; x <= node_max.X; x++, vi++) {
				if (vm->m_data[vi].getContent() != CONTENT_IGNORE)
					continue;

				if (!isInsidePyramid(layer, x, z)) {
					vm->m_data[vi] = n_air;
					continue;
				}

				// 基盘壳层 (每层底部 16 格实心板)
				if (in_shell) {
					if (local_y == shell_thickness - 1)
						vm->m_data[vi] = n_shell_floor;
					else
						vm->m_data[vi] = n_shell_wall;

					if (y > stone_surface_max_y) stone_surface_max_y = y;
					continue;
				}

				// 通天立柱网格
				if (near_pillar_z) {
					s32 p_mod_x = std::abs((s32)x % pillar_spacing);
					s32 dx = (p_mod_x > pillar_spacing / 2) ? (p_mod_x - pillar_spacing) : p_mod_x;
					s32 dz = (p_mod_z > pillar_spacing / 2) ? (p_mod_z - pillar_spacing) : p_mod_z;
					s32 d2 = dx * dx + dz * dz;

					if (d2 <= p_rad_sq) {
						if (d2 < p_inner_sq)
							vm->m_data[vi] = n_pillar_core;
						else
							vm->m_data[vi] = n_pillar_outer;

						if (y > stone_surface_max_y) stone_surface_max_y = y;
						continue;
					}
				}

				vm->m_data[vi] = n_air;
			}
		}
	}

	// 2. 放置建筑模块（以 cell_size 为网格进行跨 Chunk 裁剪缝合）
	s16 min_layer = std::max<s16>(0, node_min.Y / layer_height);
	s16 max_layer = std::max<s16>(0, node_max.Y / layer_height);

	s32 min_cell_x = floor_div(node_min.X - 160, cell_size);
	s32 max_cell_x = floor_div(node_max.X, cell_size);
	s32 min_cell_z = floor_div(node_min.Z - 160, cell_size);
	s32 max_cell_z = floor_div(node_max.Z, cell_size);

	for (s16 layer = min_layer; layer <= max_layer; layer++) {
		for (s32 cx = min_cell_x; cx <= max_cell_x; cx++) {
			for (s32 cz = min_cell_z; cz <= max_cell_z; cz++) {
				s32 center_x = cx * cell_size + cell_size / 2;
				s32 center_z = cz * cell_size + cell_size / 2;
				if (!isInsidePyramid(layer, center_x, center_z))
					continue;

				// 避开通天立柱中心点
				s32 p_cx = std::abs(center_x % pillar_spacing);
				s32 p_cz = std::abs(center_z % pillar_spacing);
				if (p_cx < pillar_radius + 16 || p_cx > pillar_spacing - pillar_radius - 16)
					continue;
				if (p_cz < pillar_radius + 16 || p_cz > pillar_spacing - pillar_radius - 16)
					continue;

				u32 cell_seed = getBlockSeed2(v3s16(cx, layer, cz), seed);
				if ((cell_seed % 3) == 0) { // 33% 概率刷新特大型结构建筑
					placeMegastructure(cx, layer, cz, cell_seed);
				}
			}
		}
	}

	if (stone_surface_max_y < node_min.Y)
		stone_surface_max_y = node_min.Y;

	return stone_surface_max_y;
}