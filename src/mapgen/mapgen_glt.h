// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2026 Voltual & CAN

#pragma once

#include "mapgen.h"
#include <string>
#include <vector>

class Schematic;

struct MapgenGLTParams : public MapgenParams
{
	s16 layer_height = 256;
	s16 shell_thickness = 16;
	s16 shrink_step = 1024;
	s16 pillar_spacing = 192;
	s16 pillar_radius = 8;
	s16 cell_size = 64;
	u16 cell_chance = 85; // 每个网格生成建筑的概率百分比 (0-100)

	float cave_width = 0.09f;
	s16 large_cave_depth = -33;
	u16 small_cave_num_min = 0;
	u16 small_cave_num_max = 0;
	u16 large_cave_num_min = 0;
	u16 large_cave_num_max = 2;
	float large_cave_flooded = 0.5f;
	s16 cavern_limit = -256;
	s16 cavern_taper = 256;
	float cavern_threshold = 0.7f;
	s16 dungeon_ymin = -31000;
	s16 dungeon_ymax = 0;

	NoiseParams np_filler_depth;
	NoiseParams np_zone_select;
	NoiseParams np_cave1;
	NoiseParams np_cave2;
	NoiseParams np_cavern;
	NoiseParams np_dungeons;

	MapgenGLTParams();
	~MapgenGLTParams() = default;

	void readParams(const Settings *settings);
	void writeParams(Settings *settings) const;
	void setDefaultSettings(Settings *settings);
};

struct GLTSchematicDef {
	std::string filename;
	v3s16 size;
	s16 anchor_y;
	bool force_place;
	u32 weight = 10; // 权重值，越大出现越频繁
	Schematic *schem = nullptr;
};

class MapgenGLT : public MapgenBasic
{
public:
	MapgenGLT(MapgenGLTParams *params, EmergeParams *emerge);
	~MapgenGLT();

	virtual MapgenType getType() const { return MAPGEN_GLT; }

	virtual void makeChunk(BlockMakeData *data);
	int getSpawnLevelAtPoint(v2s16 p);
	s16 generateTerrain();

private:
	s16 layer_height;
	s16 shell_thickness;
	s16 shrink_step;
	s16 pillar_spacing;
	s16 pillar_radius;
	s16 cell_size;
	
	u16 cell_chance;
	u32 m_total_weight = 0;

	content_t c_shell_wall;
	content_t c_shell_floor;
	content_t c_pillar_core;
	content_t c_pillar_outer;
	content_t c_bg_wall;
	content_t c_bg_window;
	content_t c_air;

	Noise *noise_zone_select = nullptr;

	std::vector<GLTSchematicDef> m_schems;
	void loadSchematics();
	void placeMegastructure(s32 cell_x, s16 layer, s32 cell_z, u32 cell_seed);
	bool isInsidePyramid(s16 layer, s16 x, s16 z) const;
};