#include "sawit_game.hpp"
#include "../drivers/vga.hpp"

static uint32_t rng_state = 0x5A172026u;

static uint32_t next_rand() {
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state;
}

static void draw_str_at(size_t x, size_t y, const char* s, uint8_t attr) {
    for (size_t i = 0; s[i] != '\0'; i++) {
        VGADriver::put_at(x + i, y, s[i], attr);
    }
}

static void draw_number_at(size_t x, size_t y, uint32_t val, uint8_t attr) {
    char buf[16];
    int len = 0;
    if (val == 0) {
        buf[len++] = '0';
    } else {
        while (val > 0 && len < 15) {
            buf[len++] = '0' + (char)(val % 10u);
            val /= 10u;
        }
    }

    for (int i = len - 1; i >= 0; i--) {
        VGADriver::put_at(x++, y, buf[i], attr);
    }
}

static void draw_truck(size_t truck_x, size_t truck_y) {
    uint8_t bed_attr   = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t cab_attr   = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t wheel_attr = VGADriver::make_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    draw_str_at(truck_x,      truck_y,     "[==SAWIT==]", bed_attr);
    draw_str_at(truck_x + 11, truck_y,     "[CAB]", cab_attr);

    draw_str_at(truck_x + 1,  truck_y + 1, "(O)     (O)", wheel_attr);
    draw_str_at(truck_x + 12, truck_y + 1, "(O)", wheel_attr);
}

static void draw_palm_bunch(size_t px, size_t py) {
    uint8_t leaf_attr  = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t fruit_attr = VGADriver::make_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);

    VGADriver::put_at(px + 1, py,     '^', leaf_attr);
    VGADriver::put_at(px,     py + 1, (char)0xDB, fruit_attr);
    VGADriver::put_at(px + 1, py + 1, '@', fruit_attr);
    VGADriver::put_at(px + 2, py + 1, (char)0xDB, fruit_attr);
}

static void draw_stock_graph(const uint32_t* history, size_t count, uint32_t current_price) {
    uint8_t title_attr = VGADriver::make_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    uint8_t label_attr = VGADriver::make_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
    uint8_t grid_attr  = VGADriver::make_color(VGA_COLOR_DARK_GREY, VGA_COLOR_BLACK);
    uint8_t up_attr    = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t down_attr  = VGADriver::make_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);

    size_t gx = 54;
    size_t gy = 1;
    size_t gw = 24;
    size_t plot_top = gy + 3;
    size_t plot_h   = 5;

    draw_str_at(gx, gy, "GRAFIK SAHAM CPO", title_attr);
    draw_str_at(gx, gy + 1, "Harga: Rp ", label_attr);
    uint8_t price_attr = (current_price >= 2800u) ? up_attr : down_attr;
    draw_number_at(gx + 10, gy + 1, current_price, price_attr);

    for (size_t r = 0; r < plot_h; r++) {
        for (size_t c = 0; c < gw; c++) {
            VGADriver::put_at(gx + c, plot_top + r, '.', grid_attr);
        }
    }

    size_t start_idx = (count > gw) ? (count - gw) : 0;
    size_t cols_to_draw = count - start_idx;

    for (size_t i = 0; i < cols_to_draw; i++) {
        uint32_t p = history[start_idx + i];
        uint32_t norm = (p > 1500u) ? (p - 1500u) : 0u;
        size_t bar_h = (size_t)((norm * plot_h) / 3000u);
        if (bar_h == 0) bar_h = 1;
        if (bar_h > plot_h) bar_h = plot_h;

        uint8_t col_attr = (p >= 2800u) ? up_attr : down_attr;
        for (size_t h = 0; h < bar_h; h++) {
            size_t py = plot_top + (plot_h - 1 - h);
            VGADriver::put_at(gx + i, py, (char)0xDB, col_attr);
        }
    }
}

void cmd_sawit_game() {
    uint8_t hud_attr    = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t val_attr    = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t warn_attr   = VGADriver::make_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    uint8_t border_attr = VGADriver::make_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    uint8_t black_attr  = VGADriver::make_color(VGA_COLOR_BLACK, VGA_COLOR_BLACK);

    const size_t play_left  = 1;
    const size_t play_right = 51;
    const size_t truck_y    = 21;
    const size_t truck_w    = 15;
    const size_t cab_step   = 6;
    const size_t palm_fall_step = 2; // Sawit jatuh lebih cepat per tick

    size_t truck_x = 18;
    uint32_t money = 0;
    uint32_t caught = 0;
    uint32_t missed = 0;
    const uint32_t max_missed = 3;

    uint32_t price_history[32];
    size_t hist_count = 0;
    uint32_t market_price = 2800;
    price_history[hist_count++] = market_price;

    size_t palm_x = 12;
    size_t palm_y = 2;
    uint32_t tick = 0;
    bool game_over = false;
    bool quit_early = false;

    while (!game_over && !quit_early) {
        for (size_t y = 0; y < VGADriver::HEIGHT; y++) {
            for (size_t x = 0; x < VGADriver::WIDTH; x++) {
                VGADriver::put_at(x, y, ' ', black_attr);
            }
        }

        for (size_t y = 0; y < VGADriver::HEIGHT; y++) {
            VGADriver::put_at(52, y, '|', border_attr);
        }

        draw_str_at(1, 0, "UANG: Rp ", hud_attr);
        draw_number_at(10, 0, money, val_attr);

        draw_str_at(24, 0, "PANEN:", hud_attr);
        draw_number_at(31, 0, caught, val_attr);

        draw_str_at(36, 0, "MISS:", hud_attr);
        draw_number_at(42, 0, missed, warn_attr);
        VGADriver::put_at(43, 0, '/', hud_attr);
        draw_number_at(44, 0, max_missed, hud_attr);

        draw_str_at(54, 11, "Kontrol: A/D atau <-/->", hud_attr);
        draw_str_at(54, 13, "ESC / Q : Keluar game", warn_attr);
        draw_str_at(54, 15, "Cuan ikut harga CPO", val_attr);
        draw_str_at(54, 17, "Miss 3x = GAME OVER", warn_attr);

        if (tick % 4 == 0 && tick > 0) {
            int delta = (int)(next_rand() % 900u) - 420;
            int next_p = (int)market_price + delta;
            if (next_p < 1600) next_p = 1600;
            if (next_p > 4400) next_p = 4400;
            market_price = (uint32_t)next_p;

            if (hist_count < 32) {
                price_history[hist_count++] = market_price;
            } else {
                for (size_t i = 1; i < 32; i++) {
                    price_history[i - 1] = price_history[i];
                }
                price_history[31] = market_price;
            }
        }

        draw_stock_graph(price_history, hist_count, market_price);
        draw_palm_bunch(palm_x, palm_y);
        draw_truck(truck_x, truck_y);

        for (volatile uint32_t d = 0; d < 5500000; d++) {
            if (inb(0x64) & 0x01) {
                uint8_t sc = inb(0x60);
                if (!(sc & 0x80)) {
                    if (sc == 0x01 || sc == 0x10) {
                        quit_early = true;
                        break;
                    } else if (sc == 0x1E || sc == 0x4B) {
                        if (truck_x > play_left + cab_step) {
                            truck_x -= cab_step;
                        } else {
                            truck_x = play_left;
                        }
                    } else if (sc == 0x20 || sc == 0x4D) {
                        if (truck_x + truck_w + cab_step < play_right) {
                            truck_x += cab_step;
                        } else {
                            truck_x = play_right - truck_w;
                        }
                    }
                }
            }
        }

        if (quit_early) {
            break;
        }

        palm_y += palm_fall_step;
        if (palm_y >= truck_y) {
            bool is_caught = (palm_x + 2 >= truck_x) && (palm_x <= truck_x + truck_w);
            if (is_caught) {
                uint32_t payout = (market_price * 10u) / 100u;
                money += payout;
                caught++;
            } else {
                missed++;
                if (missed >= max_missed) {
                    game_over = true;
                    break;
                }
            }

            palm_x = play_left + 1 + (next_rand() % (play_right - play_left - 5));
            palm_y = 2;
        }

        tick++;
    }

    VGADriver::clear();

    if (quit_early) {
        draw_str_at(11, 9,  "======================================================", border_attr);
        draw_str_at(13, 11, "Anda keluar dari sawitgame lebih awal.", val_attr);
        draw_str_at(13, 13, "Total Sawit Tertangkap : ", hud_attr);
        draw_number_at(39, 13, caught, val_attr);
        draw_str_at(13, 14, "Total Uang Didapat     : Rp ", hud_attr);
        draw_number_at(41, 14, money, val_attr);
        draw_str_at(11, 16, "======================================================", border_attr);
        draw_str_at(13, 18, "Tekan tombol apa saja untuk kembali ke CLI...", hud_attr);
    } else {
        draw_str_at(11, 9,  "======================================================", warn_attr);
        draw_str_at(13, 11, "Anda telah diganti karena inkompeten", warn_attr);
        draw_str_at(13, 13, "Total Sawit Tertangkap : ", hud_attr);
        draw_number_at(39, 13, caught, val_attr);
        draw_str_at(13, 14, "Total Uang Didapat     : Rp ", hud_attr);
        draw_number_at(41, 14, money, val_attr);
        draw_str_at(11, 16, "======================================================", warn_attr);
        draw_str_at(13, 18, "Tekan tombol apa saja untuk kembali ke CLI...", hud_attr);
    }

    while (true) {
        if (inb(0x64) & 0x01) {
            (void)inb(0x60);
            break;
        }
    }

    VGADriver::clear();
}