#include "raylib.h"
#include "tetris.h"

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <vector>

// Release 版改用 Windows 子系统：不弹出多余的黑色控制台窗口
// （Debug 版保留控制台，方便看 raylib 日志）
#if defined(NDEBUG)
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#endif

// ==================== 画面布局参数 ====================
const int CELL = 30;                                 // 棋盘每格 30 像素
const int BOARD_X = 40;                              // 棋盘左上角像素坐标
const int BOARD_Y = 30;
const int PANEL_X = BOARD_X + board_w * CELL + 30;   // 右侧信息栏 x 坐标
const int PREVIEW_CELL = 22;                         // 预览小格尺寸

// 背景色，主循环和消行动画里共用
static const Color BG_COLOR{ 22, 22, 30, 255 };

// ==================== 手感参数（帧，60 FPS） ====================
const int DAS_DELAY_FRAMES = 10;    // 按住方向键约 0.17 秒后开始连发
const int DAS_REPEAT_FRAMES = 4;    // 连发间隔：每 4 帧移动一格
const int SOFT_REPEAT_FRAMES = 3;   // 按住软降：每 3 帧下落一格

// ==================== 音效 ====================
static Sound snd_move, snd_rotate, snd_lock, snd_clear, snd_drop, snd_hold, snd_over;

// 生成一个扫频音效：正弦波 + 线性衰减包络（不需要外部音频文件）
static Sound make_sound(float start_freq, float end_freq, float seconds, float volume) {
	const int sample_rate = 44100;
	int count = (int)(sample_rate * seconds);
	std::vector<short> data(count);
	float phase = 0.0f;
	const float two_pi = 6.28318530718f;
	for (int i = 0; i < count; i++) {
		float u = (float)i / (float)count;
		float freq = start_freq + (end_freq - start_freq) * u;
		phase += two_pi * freq / (float)sample_rate;
		float envelope = 1.0f - u;   // 线性衰减，避免结尾爆音
		data[i] = (short)(sinf(phase) * envelope * volume * 32767.0f);
	}
	Wave wave = { 0 };
	wave.frameCount = (unsigned int)count;
	wave.sampleRate = (unsigned int)sample_rate;
	wave.sampleSize = 16;
	wave.channels = 1;
	wave.data = data.data();
	return LoadSoundFromWave(wave);
}

// 只有音频设备可用时才播放，防止无音频环境出错
static void play(const Sound& sound) {
	if (IsAudioDeviceReady()) PlaySound(sound);
}

// ==================== 7 种方块的颜色 ====================
static const Color PIECE_COLORS[7] = {
	Color{ 230, 190,  40, 255 },   // 0: O 黄色
	Color{  60, 100, 220, 255 },   // 1: J 蓝色
	Color{ 170,  70, 200, 255 },   // 2: T 紫色
	Color{ 240, 160,  50, 255 },   // 3: L 橙色
	Color{  70, 200, 220, 255 },   // 4: I 青色
	Color{  80, 200, 100, 255 },   // 5: S 绿色
	Color{ 220,  70,  80, 255 }    // 6: Z 红色
};

static Color piece_color(int type) {
	return PIECE_COLORS[type];
}

// ==================== 字体与中文 UI ====================
static Font ui_font;                 // UI 字体（加载失败时退回 raylib 默认字体）
static bool custom_font_loaded = false;
static bool chinese_ui = false;      // 是否成功启用中文 UI

// 文本标签（加载字体后决定中英文）
static const char* TXT_SCORE = "Score";
static const char* TXT_LEVEL = "Level";
static const char* TXT_LINES = "Lines";
static const char* TXT_NEXT = "Next";
static const char* TXT_HOLD = "Hold";
static const char* TXT_PAUSED = "PAUSED";
static const char* TXT_RESUME = "Press P to resume";
static const char* TXT_GAME_OVER = "GAME OVER";
static const char* TXT_FINAL_FMT = "Final Score: %d";
static const char* TXT_RESTART = "Press R to restart";
static const char* TXT_CONTROLS = "A/D move   S down   W rotate   C hold   SPACE drop";

// 界面里用到的全部中文字符（只从字体里加载这些字形，纹理很小）
static const char* CHINESE_GLYPHS =
	"分数等级行下一块暂存停按继续游戏结束最终重新开始移动落旋转空格硬降";

// 把 UTF-8 字符串解码成码点，追加到 out 数组，返回新的数量
static int collect_codepoints(const char* text, int* out, int count) {
	const unsigned char* p = (const unsigned char*)text;
	while (*p) {
		int cp = 0;
		if (*p < 0x80) { cp = *p; p += 1; }
		else if ((*p >> 5) == 0x6) {
			cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F);
			p += 2;
		}
		else if ((*p >> 4) == 0xE) {
			cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
			p += 3;
		}
		else {
			cp = ((*p & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
				((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
			p += 4;
		}
		out[count++] = cp;
	}
	return count;
}

// 加载中文字体（优先黑体 → 楷体 → 仿宋）；失败则英文 + 默认字体
static void load_ui_font() {
	int codepoints[512];
	int count = 0;
	for (int c = 32; c <= 126; c++) codepoints[count++] = c;   // ASCII 字符
	count = collect_codepoints(CHINESE_GLYPHS, codepoints, count);

	const char* candidates[] = {
		"C:/Windows/Fonts/simhei.ttf",   // 黑体
		"C:/Windows/Fonts/simkai.ttf",   // 楷体
		"C:/Windows/Fonts/simfang.ttf"   // 仿宋
	};
	const int font_size = 64;
	for (const char* path : candidates) {
		if (!FileExists(path)) continue;
		Font f = LoadFontEx(path, font_size, codepoints, count);
		if (f.baseSize == font_size) {   // 成功（失败会退回默认字体，baseSize=10）
			ui_font = f;
			SetTextureFilter(ui_font.texture, TEXTURE_FILTER_BILINEAR);
			custom_font_loaded = true;
			chinese_ui = true;
			break;
		}
	}
	if (!custom_font_loaded) ui_font = GetFontDefault();

	if (chinese_ui) {
		TXT_SCORE = "分数"; TXT_LEVEL = "等级"; TXT_LINES = "行数";
		TXT_NEXT = "下一块"; TXT_HOLD = "暂存";
		TXT_PAUSED = "暂停"; TXT_RESUME = "按 P 继续";
		TXT_GAME_OVER = "游戏结束";
		TXT_FINAL_FMT = "最终分数: %d";
		TXT_RESTART = "按 R 重新开始";
		TXT_CONTROLS = "A/D 移动   S 下落   W 旋转   C 暂存   空格 硬降";
	}
}

// 用 UI 字体画一段文字
static void draw_text(const char* text, float x, float y, float size, Color color) {
	DrawTextEx(ui_font, text, Vector2{ x, y }, size, 1.0f, color);
}

// 文字宽度（用于水平居中）
static float text_width(const char* text, float size) {
	return MeasureTextEx(ui_font, text, size, 1.0f).x;
}

// ==================== 绘制函数 ====================

// 画一个棋盘格子：内缩 2px 留出网格线，顶部加一道高光
static void draw_cell(int row, int col, Color color) {
	int x = BOARD_X + col * CELL;
	int y = BOARD_Y + row * CELL;
	DrawRectangle(x + 2, y + 2, CELL - 4, CELL - 4, color);
	DrawRectangle(x + 2, y + 2, CELL - 4, 4, Fade(WHITE, 0.30f));
}

// 画一个半透明的落点影子格子
static void draw_ghost_cell(int row, int col, Color color) {
	int x = BOARD_X + col * CELL;
	int y = BOARD_Y + row * CELL;
	DrawRectangle(x + 2, y + 2, CELL - 4, CELL - 4, Fade(color, 0.18f));
	DrawRectangleLinesEx(
		Rectangle{ (float)(x + 2), (float)(y + 2), (float)(CELL - 4), (float)(CELL - 4) },
		2.0f, Fade(color, 0.55f));
}

// 画棋盘上已锁定的方块、落点影子，以及当前正在操作的方块
static void draw_pieces() {
	// 已锁定：棋盘里存的是 '0'~'6'（方块类型）；'=' 是消行闪烁标记
	for (int i = 0; i < board_h; i++) {
		for (int j = 0; j < board_w; j++) {
			char c = board[i][j];
			if (c == '=') draw_cell(i, j, RAYWHITE);
			else if (c >= '0' && c <= '6') draw_cell(i, j, piece_color(c - '0'));
		}
	}
	// 落点影子：从当前位置一直往下试探，算出最终落点
	if (can_place(piece.row, piece.col)) {
		int ghost_r = piece.row;
		while (can_place(ghost_r + 1, piece.col)) ghost_r++;
		if (ghost_r != piece.row) {   // 已经在落点时不必重复画
			for (const auto& rc : rot_shape[piece.type][piece.rot]) {
				draw_ghost_cell(ghost_r + rc[0], piece.col + rc[1],
					piece_color(piece.type));
			}
		}
	}
	// 当前方块：直接用游戏逻辑提供的 in_block 判断
	for (int i = 0; i < board_h; i++) {
		for (int j = 0; j < board_w; j++) {
			if (in_block(i, j)) draw_cell(i, j, piece_color(piece.type));
		}
	}
}

// 画预览区（Next / Hold）的小方块；type 为 -1 表示空
static void draw_preview(int type, int x, int y) {
	if (type < 0) return;
	for (const auto& rc : rot_shape[type][0]) {   // 预览固定用旋转态 0
		DrawRectangle(x + rc[1] * PREVIEW_CELL, y + rc[0] * PREVIEW_CELL,
			PREVIEW_CELL - 2, PREVIEW_CELL - 2, piece_color(type));
	}
}

// 画一帧完整画面：棋盘、方块、HUD、操作说明
static void draw_scene(int score, int level, int lines) {
	// 棋盘底色
	DrawRectangle(BOARD_X, BOARD_Y, board_w * CELL, board_h * CELL,
		Color{ 38, 38, 50, 255 });

	// 网格线
	for (int i = 0; i <= board_h; i++) {
		DrawLine(BOARD_X, BOARD_Y + i * CELL,
			BOARD_X + board_w * CELL, BOARD_Y + i * CELL,
			Color{ 60, 60, 78, 255 });
	}
	for (int j = 0; j <= board_w; j++) {
		DrawLine(BOARD_X + j * CELL, BOARD_Y,
			BOARD_X + j * CELL, BOARD_Y + board_h * CELL,
			Color{ 60, 60, 78, 255 });
	}

	// 方块（已锁定 + 当前操作）
	draw_pieces();

	// 棋盘边框
	DrawRectangleLines(BOARD_X - 1, BOARD_Y - 1,
		board_w * CELL + 2, board_h * CELL + 2,
		Color{ 100, 100, 125, 255 });

	// 右侧 HUD
	draw_text("TETRIS", PANEL_X, BOARD_Y, 30, RAYWHITE);
	draw_text(TXT_SCORE, PANEL_X, 85, 16, GRAY);
	draw_text(TextFormat("%d", score), PANEL_X, 103, 26, RAYWHITE);
	draw_text(TXT_LEVEL, PANEL_X, 150, 16, GRAY);
	draw_text(TextFormat("%d", level), PANEL_X, 168, 26, RAYWHITE);
	draw_text(TXT_LINES, PANEL_X, 215, 16, GRAY);
	draw_text(TextFormat("%d", lines), PANEL_X, 233, 26, RAYWHITE);
	draw_text(TXT_NEXT, PANEL_X, 290, 16, GRAY);
	draw_preview(next_type, PANEL_X, 312);
	draw_text(TXT_HOLD, PANEL_X, 420, 16, GRAY);
	draw_preview(hold_type, PANEL_X, 442);

	// 底部操作说明
	draw_text(TXT_CONTROLS, BOARD_X, BOARD_Y + board_h * CELL + 15, 16, GRAY);
}

// 在屏幕水平居中画一行字
static void draw_center_text(const char* text, float y, float size, Color color) {
	float x = (GetScreenWidth() - text_width(text, size)) / 2.0f;
	DrawTextEx(ui_font, text, Vector2{ x, y }, size, 1.0f, color);
}

// 暂停遮罩
static void draw_pause_overlay() {
	DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.55f));
	draw_center_text(TXT_PAUSED, 290, 40, RAYWHITE);
	draw_center_text(TXT_RESUME, 350, 18, LIGHTGRAY);
}

// 游戏结束遮罩
static void draw_game_over_overlay(int score) {
	DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
	draw_center_text(TXT_GAME_OVER, 265, 42, RED);
	draw_center_text(TextFormat(TXT_FINAL_FMT, score), 330, 24, RAYWHITE);
	draw_center_text(TXT_RESTART, 382, 18, LIGHTGRAY);
}

// ==================== 游戏流程函数 ====================

// 尝试水平移动一格，成功返回 true
static bool move_horizontal(int dir) {
	if (can_place(piece.row, piece.col + dir)) {
		piece.col += dir;
		return true;
	}
	return false;
}

// 方块落地后的完整流程：锁定 → 消行闪烁 → 消行 → 计分/升级 → 生成下一块
// 返回 false 表示新方块在出生点放不下（游戏结束）
static bool lock_and_spawn(int& score, int& lines, int& level, int& drop_frames) {
	lock();
	play(snd_lock);

	// 把满行临时标成 '='，先画一帧让玩家看到，再真正删除
	bool any_full = false;
	for (int i = 0; i < board_h; i++) {
		bool full = true;
		for (int j = 0; j < board_w; j++) {
			if (board[i][j] == '*') { full = false; break; }
		}
		if (full) {
			for (int j = 0; j < board_w; j++) board[i][j] = '=';
			any_full = true;
		}
	}
	if (any_full) {
		BeginDrawing();
		ClearBackground(BG_COLOR);
		draw_scene(score, level, lines);
		EndDrawing();
		WaitTime(0.08);   // 停 80ms 展示闪烁
	}

	int cleared = clear_lines();
	if (cleared > 0) {
		play(snd_clear);
		// 一次消 1/2/3/4 行的基础分，再乘以当前等级
		static const int points[5] = { 0, 100, 300, 500, 800 };
		score += points[cleared] * level;
		lines += cleared;
		level = lines / 10 + 1;

		// 等级提高后加快下落速度，最快 6 帧一格
		drop_frames = 30 - (level - 1) * 3;
		if (drop_frames < 6) drop_frames = 6;
	}

	spawn_next();
	return can_place(piece.row, piece.col);   // 出生点被占 → 游戏结束
}

int main() {
	InitWindow(560, 700, "俄罗斯方块 - Tetris");
	SetTargetFPS(60);

	// 加载 UI 字体（中文字体加载成功则界面显示中文）
	load_ui_font();

	// ===== 初始化音频并生成音效 =====
	InitAudioDevice();
	if (IsAudioDeviceReady()) {
		snd_move   = make_sound(660.0f, 660.0f, 0.03f, 0.20f);   // 移动
		snd_rotate = make_sound(900.0f, 900.0f, 0.04f, 0.18f);   // 旋转
		snd_lock   = make_sound(160.0f, 120.0f, 0.08f, 0.30f);   // 锁定
		snd_clear  = make_sound(600.0f, 1400.0f, 0.15f, 0.25f);  // 消行
		snd_drop   = make_sound(300.0f, 120.0f, 0.06f, 0.25f);   // 硬降
		snd_hold   = make_sound(500.0f, 800.0f, 0.05f, 0.20f);   // 暂存
		snd_over   = make_sound(300.0f, 80.0f, 0.50f, 0.30f);    // 游戏结束
	}

	// ===== 初始化游戏逻辑 =====
	build_rotations();
	srand((unsigned)time(nullptr));
	init_piece_source();
	spawn_next();

	int score = 0;              // 总分
	int lines = 0;              // 累计消行数
	int level = 1;              // 等级
	int drop_frames = 30;       // 每多少帧自动下落一格
	int frame = 0;              // 重力计时器
	int lock_timer = 0;         // 落地缓冲计时器
	const int lock_delay_frames = 30;   // 落地后约 0.5 秒内还能调整
	bool paused = false;
	bool game_over = false;
	bool prev_game_over = false;   // 上一帧是否已游戏结束（用于只播一次提示音）
	int das_dir = 0;               // 当前按住的方向（-1 左 / +1 右 / 0 无）
	int das_timer = 0;             // 按住方向键的帧数
	int soft_timer = 0;            // 按住软降的帧数

	while (!WindowShouldClose()) {
		// ---------- 1. 全局按键 ----------
		if (IsKeyPressed(KEY_P) && !game_over) paused = !paused;
		if (IsKeyPressed(KEY_Q)) break;

		// 游戏结束后按 R 重开
		if (game_over && IsKeyPressed(KEY_R)) {
			for (auto& row : board) for (auto& c : row) c = '*';
			hold_type = -1;
			init_piece_source();
			spawn_next();
			score = 0; lines = 0; level = 1;
			drop_frames = 30;
			frame = 0; lock_timer = 0;
			das_dir = 0; das_timer = 0; soft_timer = 0;
			paused = false; game_over = false;
		}

		// ---------- 2. 游戏操作 ----------
		if (!paused && !game_over) {
			// ----- 左右移动：DAS（长按延迟连发） -----
			int dir = 0;
			if (IsKeyDown(KEY_A)) dir = -1;
			else if (IsKeyDown(KEY_D)) dir = 1;

			if (dir == 0) {
				das_dir = 0;
				das_timer = 0;
			}
			else if (dir != das_dir) {
				// 刚按下（或换方向）：立即移动一格
				das_dir = dir;
				das_timer = 0;
				if (move_horizontal(dir)) {
					lock_timer = 0;
					play(snd_move);
				}
			}
			else {
				// 持续按住：延迟后开始按固定间隔连发
				das_timer++;
				if (das_timer >= DAS_DELAY_FRAMES &&
					(das_timer - DAS_DELAY_FRAMES) % DAS_REPEAT_FRAMES == 0) {
					if (move_horizontal(dir)) {
						lock_timer = 0;
						play(snd_move);
					}
				}
			}

			// ----- 软降：按下立即一格，按住连发 -----
			if (IsKeyPressed(KEY_S)) {
				if (can_place(piece.row + 1, piece.col)) {
					piece.row++;
					lock_timer = 0;
				}
				soft_timer = 0;
			}
			else if (IsKeyDown(KEY_S)) {
				if (++soft_timer >= SOFT_REPEAT_FRAMES) {
					soft_timer = 0;
					if (can_place(piece.row + 1, piece.col)) {
						piece.row++;
						lock_timer = 0;
					}
				}
			}
			else {
				soft_timer = 0;
			}

			// ----- 旋转 / 暂存 / 硬降 -----
			if (IsKeyPressed(KEY_W)) {
				if (try_rotate()) {   // 旋转成功重置缓冲
					lock_timer = 0;
					play(snd_rotate);
				}
			}
			if (IsKeyPressed(KEY_C)) {
				if (try_hold()) {     // 暂存/交换
					play(snd_hold);
					game_over = !can_place(piece.row, piece.col);
					frame = 0; lock_timer = 0;
				}
			}
			if (IsKeyPressed(KEY_SPACE)) {
				hard_drop();          // 硬降后立刻锁定
				play(snd_drop);
				game_over = !lock_and_spawn(score, lines, level, drop_frames);
				frame = 0; lock_timer = 0;
			}
		}

		// ---------- 3. 重力 + 落地缓冲 ----------
		if (!paused && !game_over) {
			if (++frame >= drop_frames) {
				frame = 0;
				if (can_place(piece.row + 1, piece.col)) piece.row++;
			}
			// 落不下去后开始倒计时，期间移动/旋转会重置
			if (can_place(piece.row + 1, piece.col)) {
				lock_timer = 0;
			}
			else if (++lock_timer >= lock_delay_frames) {
				lock_timer = 0;
				frame = 0;
				game_over = !lock_and_spawn(score, lines, level, drop_frames);
			}
		}

		// 游戏结束时只播放一次提示音
		if (game_over && !prev_game_over) play(snd_over);
		prev_game_over = game_over;

		// ---------- 4. 绘制 ----------
		BeginDrawing();
		ClearBackground(BG_COLOR);
		draw_scene(score, level, lines);
		if (paused) draw_pause_overlay();
		if (game_over) draw_game_over_overlay(score);
		EndDrawing();
	}

	// 释放音效并关闭音频设备
	if (IsAudioDeviceReady()) {
		UnloadSound(snd_move);
		UnloadSound(snd_rotate);
		UnloadSound(snd_lock);
		UnloadSound(snd_clear);
		UnloadSound(snd_drop);
		UnloadSound(snd_hold);
		UnloadSound(snd_over);
		CloseAudioDevice();
	}
	if (custom_font_loaded) UnloadFont(ui_font);
	CloseWindow();
	return 0;
}
