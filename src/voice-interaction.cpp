// Voice-interaction.cpp
// COMP09041 - AI Programming for Games | Group Assignment
// ──────────────────────────────────────────────────────────────────────────────
// Person 1 (B008338239) contributions (Tasks 1, 7, 8)
//         Task 1 - ImGui HUD showing sweets and Golden Fleece, updates in real time
//         Task 7 - Grim Reaper trade, verbal offers without items are declined
//         Task 8 - King trade, successful handover concludes the game
// ──────────────────────────────────────────────────────────────────────────────
// Person 2 ()  contributions (Tasks)
//         Task  -
// ──────────────────────────────────────────────────────────────────────────────
// Person 3 () contributions (Tasks)
//         Task  -
// ──────────────────────────────────────────────────────────────────────────────
// ── Additional features added by Person 1 (B008338239) ──────────────────────
//
// Visual improvements:
//   - Stone tile checkered floor with grid lines
//   - Pixel art beating hearts (top right) showing lives
//   - Quest log (bottom right) tracking progress through 3 steps
//
// Gameplay additions:
//   - Lives system: player starts with 3 lives
//   - Ghost enemy: chases player, touch = lose 1 life + slow down
//   - Ghost disappears on touch, returns randomly after 10-20 seconds
//   - Speed penalty increases as lives are lost
//   - Random candy: sweets appear/disappear at random positions every 8 seconds
//   - Star powerup: appears once after 5s, collect for speed boost + restore life
//   - Countdown timer shown in HUD
//   - Victory screen shows completion time
//   - Game Over screen when all lives are lost
//
// Note: Extra features do not affect Tasks 1, 7, 8 which are fully intact.
// AI was used to help me with some aspects of the codejust for adding additional features as i kept getting eroors and was unsure how to fix the errors.
// ─────────────────────────────────────────────────────────────────────────────

#include "aipfg/sdl3-context.hpp"
#include "aipfg/sdl3-sprite-sheet.hpp"
#include "aipfg/sdl3-sprite.hpp"
#include "aipfg/sdl3-typedefs.hpp"
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <exception>
#include <future>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

//Person 1: game states and enums
enum class NpcId { Reaper, King };
enum class GameState { Playing, Victory, GameOver };

//Person 1: tracks what player is holding such as the sweets or the golden fleece
struct Inventory { int sweets = 0; bool golden_fleece = false; };

// Person 1: teammates set these after LLM parses speech
struct LlmSignal
{
    bool player_offered_sweets_to_reaper = false;
    bool player_offered_fleece_to_king = false;
};
//Person 1: distance squared between two sprite centres
static float dist_sq(const Sprite& a, const Sprite& b)
{
    const AABB aa = a.aabb(), ba = b.aabb();
    float dx = (aa.x + aa.w * 0.5f) - (ba.x + ba.w * 0.5f);
    float dy = (aa.y + aa.h * 0.5f) - (ba.y + ba.h * 0.5f);
    return dx * dx + dy * dy;

}
//Person 1:small shiny bouncing star - This feature was added to make the ganme more fun and interesting.
static void draw_star(SDL_Renderer* r, float cx, float cy, float radius)
{
    const float PI = 3.14159265f;
    for (int i = 0; i < 5; i++)
    {
        float a1 = -PI / 2.0f + (2.0f * PI / 5) * i;
        float a2 = a1 + PI / 5.0f;
        float a3 = a1 + 2.0f * PI / 5.0f;
        float inn = radius * 0.45f;
        SDL_Vertex t1[3] = {
            {{cx,cy},{1,1,0.7f,1},{0,0}},
            {{cx + radius * SDL_cosf(a1),cy + radius * SDL_sinf(a1)},{1,0.85f,0,1},{0,0}},
            {{cx + inn * SDL_cosf(a2),cy + inn * SDL_sinf(a2)},{1,0.7f,0,1},{0,0}}
        };
        SDL_Vertex t2[3] = {
            {{cx,cy},{1,1,0.7f,1},{0,0}},
            {{cx + inn * SDL_cosf(a2),cy + inn * SDL_sinf(a2)},{1,0.7f,0,1},{0,0}},
            {{cx + radius * SDL_cosf(a3),cy + radius * SDL_sinf(a3)},{1,0.85f,0,1},{0,0}}
        };
        SDL_RenderGeometry(r, nullptr, t1, 3, nullptr, 0);
        SDL_RenderGeometry(r, nullptr, t2, 3, nullptr, 0);
    }
    SDL_SetRenderDrawColorFloat(r, 1, 1, 1, 1);
    SDL_FRect shine{ cx - 1.5f,cy - 1.5f,3,3 };
    SDL_RenderFillRect(r, &shine);
}

//Person 1: ghost shape made of rectangles - added this feature to make the game more fun.
static void draw_ghost(SDL_Renderer* r, float x, float y, float alpha)
{
    SDL_SetRenderDrawColorFloat(r, 0.9f, 0.9f, 1.0f, alpha);
    SDL_FRect parts[] = {
        {x + 4,y,16,14}, {x,y + 10,24,14},
        {x,y + 22,8,6}, {x + 8,y + 24,8,4}, {x + 16,y + 22,8,6}
    };
    for (auto& p : parts) SDL_RenderFillRect(r, &p);
    SDL_SetRenderDrawColorFloat(r, 0.1f, 0.1f, 0.3f, 1);
    SDL_FRect eye1{ x + 6,y + 5,4,5 }, eye2{ x + 14,y + 5,4,5 };
    SDL_RenderFillRect(r, &eye1);
    SDL_RenderFillRect(r, &eye2);
}
//Person 1: pixel art heart like the image (full = red, empty = dark outline)
// each pixel is 3x3 so the heart looks chunky and retro 
static void draw_pixel_heart(SDL_Renderer* r, float x, float y, bool full, float pulse)
{
    //Person 1: pixel grid for a heart shape (1 = filled, 0 = empty)
    // 10 columns x 9 rows
    static const int heart[9][10] = {
        {0,1,1,0,0,0,1,1,0,0},
        {1,1,1,1,0,1,1,1,1,0},
        {1,1,1,1,1,1,1,1,1,0},
        {1,1,1,1,1,1,1,1,1,0},
        {0,1,1,1,1,1,1,1,0,0},
        {0,0,1,1,1,1,1,0,0,0},
        {0,0,0,1,1,1,0,0,0,0},
        {0,0,0,0,1,0,0,0,0,0},
        {0,0,0,0,0,0,0,0,0,0},
    };

    float ps = 3.0f * pulse;

    for (int row = 0; row < 9; row++)
        for (int col = 0; col < 10; col++)
        {
            if (!heart[row][col]) continue;

            float px = x + col * ps;
            float py = y + row * ps;

            if (full)
            {
                //Person 1:  bright red body
                SDL_SetRenderDrawColorFloat(r, 0.9f, 0.1f, 0.1f, 1.0f);
                SDL_FRect pix{ px, py, ps, ps };
                SDL_RenderFillRect(r, &pix);

                //Person 1: white shine on top left pixels (rows 0-1, cols 1-2)
                if (row <= 1 && col <= 2)
                    SDL_SetRenderDrawColorFloat(r, 1.0f, 0.6f, 0.6f, 0.9f);
                else
                    SDL_SetRenderDrawColorFloat(r, 0.7f, 0.05f, 0.05f, 1.0f);
                //Person 1:  - darker bottom edge for depth
                if (row >= 5)
                    SDL_SetRenderDrawColorFloat(r, 0.55f, 0.05f, 0.05f, 1.0f);

                SDL_FRect detail{ px + 0.5f, py + 0.5f, ps - 1, ps - 1 };
                SDL_RenderFillRect(r, &detail);
            }
            else
            {
                //Person 1: empty heart: just a dark outline
                SDL_SetRenderDrawColorFloat(r, 0.35f, 0.1f, 0.1f, 0.8f);
                SDL_FRect pix{ px, py, ps, ps };
                SDL_RenderFillRect(r, &pix);
            }
        }
}

class Game
{
public:
    explicit Game(SDLContext&, int w, int h)
        : window_{ SDL_CreateWindow("Voice Interaction", w, h, SDL_WINDOW_RESIZABLE) },
        renderer_{ SDL_CreateRenderer(window_.get(), nullptr) },
        knight_sheet_{ renderer_.get(), "../resources/time_fantasy/knights_3x.json" },
        reaper_sheet_{ renderer_.get(), "../resources/time_fantasy/reaper_blade_3.json" },
        pickup_sheet_{ renderer_.get(), "../resources/time_fantasy/hallowicons_2.json" },
        player_prefix_{ "knight2" },
        player_{ knight_sheet_, player_prefix_ + "-down", 100.0f, 100.0f },
        // bibi - 3 candy sprites using original sprite sheet tags
        sweet1_{ pickup_sheet_, "sweet-yellow", 300.0f, 150.0f },
        sweet2_{ pickup_sheet_, "sweet-red",    420.0f, 200.0f },
        sweet3_{ pickup_sheet_, "sweet-blue",   180.0f, 280.0f },
        last_tick_{ SDL_GetTicks() }
    {
        if (!window_ || !renderer_)
            throw std::runtime_error(SDL_GetError());

        SDL_SetRenderVSync(renderer_.get(), 1);

        npcs_.emplace_back(reaper_sheet_, "idle", 330.0f, 240.0f);
        npcs_.emplace_back(knight_sheet_, "knight1-idle", 500.0f, 320.0f);
        //Person 1: Task 1: ImGui init
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui_ImplSDL3_InitForSDLRenderer(window_.get(), renderer_.get());
        ImGui_ImplSDLRenderer3_Init(renderer_.get());
        ImGui::StyleColorsDark();

        game_start_time_ = SDL_GetTicks();
        next_star_spawn_ = SDL_GetTicks() + 5000;
        ghost_active_ = true;
        ghost_x_ = 650.0f;
        ghost_y_ = 420.0f;
    }

    ~Game()
    {
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }

    void run()
    {
        bool running = true;
        while (running) { process_events(running); update(); render(); }
    }

private:

    void process_events(bool& running)
    {
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
            ImGui_ImplSDL3_ProcessEvent(&e); 
            if (e.type == SDL_EVENT_QUIT ||
                (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE))
                running = false;

            //Person 1: Space near NPC = start recording
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_SPACE && !e.key.repeat)
            {
                active_npc_ = nearest_npc();
                is_recording_ = active_npc_.has_value();
            }
            if (e.type == SDL_EVENT_KEY_UP && e.key.key == SDLK_SPACE)
                is_recording_ = false;
        }
    }

    bool player_collides() const
    {
        for (const auto& npc : npcs_)
            if (player_.overlaps(npc)) return true;
        return false;
    }

    std::optional<NpcId> nearest_npc() const
    {
        // bibika - find NPC within 80px
        constexpr float R2 = 80.0f * 80.0f;
        std::optional<NpcId> r; float best = R2 + 1.0f;
        if (float d = dist_sq(player_, npcs_[0]); d < R2 && d < best) { best = d; r = NpcId::Reaper; }
        if (float d = dist_sq(player_, npcs_[1]); d < R2 && d < best) { r = NpcId::King; }
        return r;
    }

    //Person 1:Task 7: Reaper only gives fleece if verbal offer AND 3 sweets held
    // Two condition must be checked for the trade to be succesfull. Player must have 3 sweets and LLM confirming the player verbally offerij the sweet5
    void apply_reaper_trade()
    {
        if (!llm_signal_.player_offered_sweets_to_reaper) return;
        if (inventory_.sweets < 3) { msg_ = "Reaper: You don't have 3 sweets!"; return; }
        inventory_.sweets -= 3;
        inventory_.golden_fleece = true;
        msg_ = "Reaper: Take the Golden Fleece!";
    }
    //Person 1:Task 8: King only accepts if verbal offer AND fleece held
    void apply_king_trade()
    {
        if (!llm_signal_.player_offered_fleece_to_king) return;
        if (!inventory_.golden_fleece) { msg_ = "King: You don't have the Fleece!"; return; }
        inventory_.golden_fleece = false;
        game_state_ = GameState::Victory;
        finish_time_ = elapsed_ms_ / 1000;
        msg_ = "King: The kingdom is saved!";
    }

    //Person 1: move a sweet to a random position and show it for 8 seconds
    void respawn_sweet(Sprite& sw, bool& visible, Uint64& hide_time)
    {
        Uint64 now = SDL_GetTicks();
        int w, h; SDL_GetWindowSize(window_.get(), &w, &h);

        //Person 1:  if hidden and 3 seconds have passed, respawn at random spot
        if (!visible && now >= hide_time + 3000)
        {
            sw.x_ = 80.0f + (float)(now % (w - 160));
            sw.y_ = 80.0f + (float)((now * 7 + (int)(size_t)&sw) % (h - 160));
            visible = true;
            hide_time = now + 8000;
            //Person 1:disappear after 8 seconds
        }

        if (visible && now >= hide_time)
            visible = false;

        //Person 1: collect if player walks over it
        if (visible && player_.overlaps(sw))
        {
            visible = false;
            hide_time = now;
            if (inventory_.sweets < 3) inventory_.sweets++;
        }
    }

    void update_sweets()
    {
        //Person 1: update each of the 3 sweets independently
        respawn_sweet(sweet1_, sweet1_visible_, sweet1_hide_);
        respawn_sweet(sweet2_, sweet2_visible_, sweet2_hide_);
        respawn_sweet(sweet3_, sweet3_visible_, sweet3_hide_);
    }

    //Person 1:ghost chases player, touch = lose life + slow down
    void update_ghost(float dt_ms)
    {
        Uint64 now = SDL_GetTicks();

        if (!ghost_active_)
        {
            //Person 1:respawn at random corner after cooldown
            if (now >= ghost_return_time_)
            {
                int c = (int)(now % 4);
                if (c == 0) { ghost_x_ = 50;  ghost_y_ = 50; }
                if (c == 1) { ghost_x_ = 650; ghost_y_ = 50; }
                if (c == 2) { ghost_x_ = 50;  ghost_y_ = 450; }
                if (c == 3) { ghost_x_ = 650; ghost_y_ = 450; }
                ghost_active_ = true;
                msg_ = "The ghost is back!";
            }
            return;
        }
        //Person 1: move ghost toward player each frame
        const AABB pa = player_.aabb();
        float dx = (pa.x + pa.w * 0.5f) - (ghost_x_ + 12);
        float dy = (pa.y + pa.h * 0.5f) - (ghost_y_ + 14);
        float len = SDL_sqrtf(dx * dx + dy * dy);
        if (len > 1) { ghost_x_ += (dx / len) * ghost_speed_ * dt_ms / 1000.0f; ghost_y_ += (dy / len) * ghost_speed_ * dt_ms / 1000.0f; }

        //Person 1:check if ghost touches player
        if (pa.x < ghost_x_ + 24 && pa.x + pa.w > ghost_x_ &&
            pa.y < ghost_y_ + 28 && pa.y + pa.h > ghost_y_ && now > slow_end_)
        {
            if (lives_ > 0) lives_--;
            slow_end_ = now + 5000;
            ghost_active_ = false;
            ghost_return_time_ = now + 10000 + (now % 10000);
            if (lives_ == 0) { game_state_ = GameState::GameOver; msg_ = "No lives left! Game Over!"; }
            else msg_ = "Ghost got you! -1 life!";
        }
    }

    //Person 1: star appears once, collect for speed boost + restore life
    void update_star()
    {
        Uint64 now = SDL_GetTicks();
        if (!star_visible_ && !star_done_ && now >= next_star_spawn_)
        {
            int w, h; SDL_GetWindowSize(window_.get(), &w, &h);
            star_x_ = 200.0f + (float)(now % 400);
            star_base_y_ = 150.0f + (float)((now * 7) % 300);
            star_visible_ = true; star_spawn_time_ = now;
        }
        if (star_visible_ && (now - star_spawn_time_) > 10000)
        {
            star_visible_ = false; star_done_ = true;
        }
        if (star_visible_)
        {
            star_y_ = star_base_y_ + SDL_sinf((float)now / 250.0f) * 10.0f; 
            const AABB pa = player_.aabb();
            if (pa.x < star_x_ + 12 && pa.x + pa.w > star_x_ - 12 &&
                pa.y < star_y_ + 12 && pa.y + pa.h > star_y_ - 12)
            {
                star_visible_ = false; star_done_ = true;
                speed_boost_end_ = now + 10000;
                if (lives_ < 3) { lives_++; msg_ = "Star! +1 life + speed boost!"; }
                else msg_ = "Star! Speed boost!";
            }
        }
    }

    void update()
    {
        Uint64 current_tick = SDL_GetTicks();
        float  dt_ms = static_cast<float>(current_tick - last_tick_);
        last_tick_ = current_tick;

        if (game_state_ != GameState::Playing) return;
        
        //Person 1:count time played

        elapsed_ms_ += (Uint64)dt_ms; 

        update_sweets();       //Person 1: random candy spawning
        apply_reaper_trade();  //Person 1:Task 7
        apply_king_trade();    //Person 1: Task 8
        llm_signal_ = {};
        update_star();         //Person 1:star powerup
        update_ghost(dt_ms);   //Person 1: ghost enemy

        const bool* keys = SDL_GetKeyboardState(nullptr);
        float vx = 0, vy = 0;
        if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) vx -= 1;
        if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) vx += 1;
        if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) vy -= 1;
        if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) vy += 1;
        if (vx == 0 && vy == 0) return;

        const std::string facing = (vx > 0) ? player_prefix_ + "-right"
            : (vx < 0) ? player_prefix_ + "-left"
            : (vy < 0) ? player_prefix_ + "-up"
            : player_prefix_ + "-down";
        if (facing != player_.tag_name()) player_.play(facing);
        player_.update(dt_ms);

        if (vx != 0 && vy != 0) { constexpr float S = 0.70711f; vx *= S; vy *= S; }

        //Person 1:speed depends on boost/slow state and lives remaining
        float spd = speed_;
        if (current_tick < speed_boost_end_) spd = speed_ * 2.0f;
        else if (current_tick < slow_end_)
        {
            float penalty = 0.4f - (3 - lives_) * 0.1f;
            if (penalty < 0.2f) penalty = 0.2f;
            spd = speed_ * penalty;
        }

        const float ds = spd * dt_ms / 1000.0f;
        player_.x_ += vx * ds; if (player_collides()) player_.x_ -= vx * ds;
        player_.y_ += vy * ds; if (player_collides()) player_.y_ -= vy * ds;

        int w, h; SDL_GetWindowSize(window_.get(), &w, &h);
        const AABB pa = player_.aabb();
        if (vx > 0 && player_.x_ > (float)w) player_.x_ = -pa.w;
        if (vx < 0 && player_.x_ < -pa.w)    player_.x_ = (float)w;
        if (vy > 0 && player_.y_ > (float)h) player_.y_ = -pa.h;
        if (vy < 0 && player_.y_ < -pa.h)    player_.y_ = (float)h;
    }

    void render()
    {
        SDL_Renderer* r = renderer_.get();
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        int w, h; SDL_GetWindowSize(window_.get(), &w, &h);

        // bibi - stone tile background
        const int tile = 48;
        for (int ty = 0; ty * tile < h; ty++)
            for (int tx = 0; tx * tile < w; tx++)
            {
                SDL_SetRenderDrawColorFloat(r,
                    (tx + ty) % 2 == 0 ? 0.20f : 0.24f,
                    (tx + ty) % 2 == 0 ? 0.18f : 0.22f,
                    (tx + ty) % 2 == 0 ? 0.26f : 0.32f, 1);
                SDL_FRect tr{ (float)(tx * tile),(float)(ty * tile),(float)tile,(float)tile };
                SDL_RenderFillRect(r, &tr);
                SDL_SetRenderDrawColorFloat(r, 0.12f, 0.11f, 0.16f, 1);
                SDL_FRect tl{ (float)(tx * tile),(float)(ty * tile),(float)tile,1 };
                SDL_FRect ll{ (float)(tx * tile),(float)(ty * tile),1,(float)tile };
                SDL_RenderFillRect(r, &tl); SDL_RenderFillRect(r, &ll);
            }

        if (star_visible_) draw_star(r, star_x_, star_y_, 12.0f); // bibi

        if (ghost_active_) 
        {
            float pulse = 0.7f + 0.3f * SDL_sinf((float)SDL_GetTicks() / 300.0f);
            draw_ghost(r, ghost_x_, ghost_y_, pulse);
        }

        //Person 1:draw original candy sprites at their random positions
        if (sweet1_visible_) sweet1_.render(r);
        if (sweet2_visible_) sweet2_.render(r);
        if (sweet3_visible_) sweet3_.render(r);

        //Person 1: draw sprites sorted by Y depth
        std::vector<std::pair<float, Sprite*>> order;
        order.reserve(1 + npcs_.size());
        const AABB pa = player_.aabb();
        order.push_back({ pa.y + pa.h, &player_ });
        for (auto& npc : npcs_) order.push_back({ npc.aabb().y + npc.aabb().h, &npc });
        std::sort(order.begin(), order.end());
        for (auto& [fy, sp] : order) sp->render(r);
        //Person 1: pixel art hearts top right, pulse when full
        Uint64 now = SDL_GetTicks();
        for (int i = 0; i < 3; i++)
        {
            bool full = i < lives_;
            //Person 1: full hearts beat using sine wave, lost hearts are still
            float pulse = full ? 1.0f + 0.08f * SDL_sinf((float)now / 350.0f + i * 0.6f) : 1.0f;
            draw_pixel_heart(r, (float)(w - 130 + i * 42), 10.0f, full, pulse);
        }

        //Person 1:Task 1: Invenroty HUD drawn every frame using the ImGui
        // Showing the sweets and Golden Fleece 
        // Update in real time, 
        ImGui::SetNextWindowPos({ 10,10 }, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.85f);
        ImGui::Begin("Inventory", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        ImGui::TextColored({ 1,0.5f,0.8f,1 }, "Sweets: %d / 3", inventory_.sweets);
        ImGui::TextColored({ 1,0.85f,0.1f,1 }, "Golden Fleece: %s", inventory_.golden_fleece ? "YES" : "NO");
        ImGui::TextColored({ 0.7f,0.9f,1,1 }, "Time: %ds", (int)(elapsed_ms_ / 1000));
        if (now < speed_boost_end_)
            ImGui::TextColored({ 1,1,0,1 }, "SPEED BOOST: %ds!", (int)((speed_boost_end_ - now) / 1000) + 1);
        else if (now < slow_end_)
            ImGui::TextColored({ 1,0.3f,0.3f,1 }, "SLOWED: %ds!", (int)((slow_end_ - now) / 1000) + 1);
        if (!ghost_active_ && now < ghost_return_time_)
            ImGui::TextColored({ 0.8f,0.8f,1,1 }, "Ghost returns: %ds", (int)((ghost_return_time_ - now) / 1000) + 1);
        if (star_visible_)
            ImGui::TextColored({ 1,0.95f,0,1 }, "* STAR: %ds left!", 10 - (int)((now - star_spawn_time_) / 1000));
        if (!msg_.empty()) { ImGui::Separator(); ImGui::TextWrapped("%s", msg_.c_str()); }
        if (is_recording_)
            ImGui::TextColored({ 1,0.2f,0.2f,1 }, "REC (hold SPACE)");
        else if (nearest_npc().has_value())
            ImGui::TextColored({ 0.6f,1,0.6f,1 }, "[SPACE] to speak");
        ImGui::End();

        //Person 1:quest log bottom right
        ImGui::SetNextWindowPos({ (float)w - 15,(float)h - 15 }, ImGuiCond_Always, { 1,1 });
        ImGui::SetNextWindowSize({ 220,0 }, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.85f);
        ImGui::Begin("Quest Log", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
        ImGui::TextColored({ 1,0.85f,0.1f,1 }, "Current Quest:");
        ImGui::Separator();
        if (inventory_.sweets >= 3)
            ImGui::TextColored({ 0.2f,1,0.2f,1 }, "[x] Collect 3 sweets");
        else
            ImGui::TextColored({ 0.7f,0.7f,0.7f,1 }, "[ ] Collect 3 sweets (%d/3)", inventory_.sweets);
        if (inventory_.golden_fleece || game_state_ == GameState::Victory)
            ImGui::TextColored({ 0.2f,1,0.2f,1 }, "[x] Trade with Grim Reaper");
        else
            ImGui::TextColored({ 0.7f,0.7f,0.7f,1 }, "[ ] Trade with Grim Reaper");
        if (game_state_ == GameState::Victory)
            ImGui::TextColored({ 0.2f,1,0.2f,1 }, "[x] Give Fleece to the King");
        else
            ImGui::TextColored({ 0.7f,0.7f,0.7f,1 }, "[ ] Give Fleece to the King");
        ImGui::End();

        //Person 1: Task 8: victory screen
        if (game_state_ == GameState::Victory)
        {
            ImGui::SetNextWindowPos({ (float)w * 0.5f,(float)h * 0.5f }, ImGuiCond_Always, { 0.5f,0.5f });
            ImGui::Begin("** VICTORY **", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
            ImGui::Text("You delivered the Golden Fleece!");
            ImGui::Text("The kingdom is saved!");
            ImGui::Spacing();
            ImGui::TextColored({ 0.7f,0.9f,1,1 }, "Completed in: %ds", (int)finish_time_);
            ImGui::Text("Press ESC to exit.");
            ImGui::End();
        }
        //Person 1:game over screen
        if (game_state_ == GameState::GameOver)
        {
            ImGui::SetNextWindowPos({ (float)w * 0.5f,(float)h * 0.5f }, ImGuiCond_Always, { 0.5f,0.5f });
            ImGui::Begin("** GAME OVER **", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove);
            ImGui::TextColored({ 1,0.2f,0.2f,1 }, "The ghost took all your lives!");
            ImGui::Text("Press ESC to exit.");
            ImGui::End();
        }

        ImGui::Render();
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), r);
        SDL_RenderPresent(r);
    }

    // ── member variables ──────────────────────────────────────────────────────
    const float           speed_ = 130.0f;
    WindowPtr             window_;
    RendererPtr           renderer_;
    SpriteSheet           knight_sheet_;
    SpriteSheet           reaper_sheet_;
    SpriteSheet           pickup_sheet_;
    std::string           player_prefix_;
    Sprite                player_;
    std::vector<Sprite>   npcs_;

    //Person 1:candy sprites (original from sprite sheet)
    Sprite                sweet1_, sweet2_, sweet3_;
    bool                  sweet1_visible_ = false;
    bool                  sweet2_visible_ = false;
    bool                  sweet3_visible_ = false;
    Uint64                sweet1_hide_ = 0;
    Uint64                sweet2_hide_ = 0;
    Uint64                sweet3_hide_ = 0;

    Uint64                last_tick_;

    //Person 1:Task 1, 7, 8
    GameState             game_state_ = GameState::Playing;
    Inventory             inventory_;
    std::string           msg_;
    bool                  is_recording_ = false;
    std::optional<NpcId>  active_npc_;
    LlmSignal             llm_signal_;

    //Person 1: lives
    int                   lives_ = 3;

    //Person 1: timer
    Uint64                game_start_time_ = 0;
    Uint64                elapsed_ms_ = 0;
    Uint64                finish_time_ = 0;

    //Person 1:ghost
    bool                  ghost_active_ = false;
    float                 ghost_x_ = 0;
    float                 ghost_y_ = 0;
    float                 ghost_speed_ = 65.0f;
    Uint64                slow_end_ = 0;
    Uint64                ghost_return_time_ = 0;
    Uint64                speed_boost_end_ = 0;
    //Person 1: star
    bool                  star_visible_ = false;
    bool                  star_done_ = false;
    float                 star_x_ = 0;
    float                 star_y_ = 0;
    float                 star_base_y_ = 0;
    Uint64                star_spawn_time_ = 0;
    Uint64                next_star_spawn_ = 0;
};

int main()
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try
    {
        SDLContext sdl;
        Game       game{ sdl, 800, 600 };
        game.run();
    }
    catch (const std::exception& e)
    {
        SDL_Log("Fatal error: %s", e.what());
        return -1;
    }
    return 0;
}