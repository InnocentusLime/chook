#include <SDL3/SDL.h>
#include <stdbool.h>
#include <glad/gl.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

#define VEC2(vx,vy) { .x = (vx), .y = (vy) }
#define VEC2_SPLAT(vx) { .x = (vx), .y = (vx) }
#define MAX(x,y) ((x) < (y) ? (y) : (x))
#define MIN(x,y) ((x) < (y) ? (x) : (y))

typedef struct { float x, y; } vec2;

float vec2_dot(vec2 v1, vec2 v2) {
    return v1.x*v2.x + v1.y*v2.y;
}

typedef struct { float x, y, w, h; } rect_t;

bool ranges_ovlp(float x1, float l1, float x2, float l2) {
    if (x1 < x2) return x1+l1 > x2;
    else return x2+l2 > x1;
}

bool rect_ovlp(const rect_t *r1, const rect_t *r2) {
    return ranges_ovlp(r1->x, r1->w, r2->x, r2->w) && 
        ranges_ovlp(r1->y, r1->h, r2->y, r2->h);
}

#define EPS 0.001

bool rect_has_point(const rect_t *r, vec2 o) {
    return (r->x-EPS <= o.x) && (o.x <= r->x+r->w+EPS) &&
           (r->y-EPS <= o.y) && (o.y <= r->y+r->h+EPS);
}

vec2 rect_point_toi(vec2 o, vec2 d, const rect_t *r) {
    float tx_enter = -INFINITY, tx_exit = INFINITY;
    if (fabsf(d.x) > EPS) {
        float tx_low = (r->x - o.x) / d.x;
        float tx_high = (r->x+r->w - o.x) / d.x;
        tx_enter = MIN(tx_low, tx_high);
        tx_exit = MAX(tx_low, tx_high);
    }

    float ty_enter = -INFINITY, ty_exit = INFINITY;
    if (fabsf(d.y) > EPS) {
        float ty_low = (r->y - o.y) / d.y;
        float ty_high = (r->y+r->h - o.y) / d.y;
        ty_enter = MIN(ty_low, ty_high);
        ty_exit = MAX(ty_low, ty_high);
    }

    vec2 res = { .x = MAX(tx_enter, ty_enter) , .y = MIN(tx_exit, ty_exit) };
    return res;
}

vec2 rect_toi(rect_t *m, rect_t *c, vec2 d) {
    float ha_w = m->w/2.0, ha_h = m->h/2.0;
    rect_t ec = { 
        .x = c->x-ha_w,
        .y = c->y-ha_h,
        .w = c->w+ha_w,
        .h = c->h+ha_h,
    };
    vec2 o = VEC2(m->x+ha_w,m->y+ha_h);
    return rect_point_toi(o, d, &ec);
}

void move_rect(rect_t *m, rect_t *cs, size_t n, vec2 mdir, float dist) {
    bool collide = false;
    for (size_t i = 0; !collide && i < n; i++) {
        vec2 toi = rect_toi(m, (cs+i), mdir);
        toi.y = MIN(toi.y, dist);
        if (toi.x >= toi.y || toi.x < 0.0) continue;
        collide = true; 
    
        collide = true;
        m->x += mdir.x*(toi.x - 2*EPS);
        m->y += mdir.y*(toi.x - 2*EPS);
    }
    if (collide) return;
    m->x += mdir.x*dist;
    m->y += mdir.y*dist;
}

char *readfile(const char *path, long *sz) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("readfile");
        return NULL;
    }
    
    fseek(f, 0, SEEK_END);
    *sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    char *contents = malloc(*sz);
    fread(contents, 1, (size_t)*sz, f);
    return contents;
}

int main(int argc, char **argv) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }

    SDL_Window *wnd = SDL_CreateWindow("SDL3", 800, 600, SDL_WINDOW_OPENGL);
    if (!wnd) {
        SDL_Log("Window creation: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    SDL_GLContext glctx = SDL_GL_CreateContext(wnd);
    if (!glctx) {
        SDL_Log("GL context creation: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(wnd, glctx);
    int version = gladLoadGL(SDL_GL_GetProcAddress);
    if (!version) {
        SDL_Log("Failed to init OpenGL");
        SDL_Quit();
        return 1;
    }

    SDL_Log("Loaded OpenGL %d.%d", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version));
    glClearColor(1.0, 0.0, 0.0, 0.0);
    SDL_GL_SetSwapInterval(1);

    GLuint v_sh = glCreateShader(GL_VERTEX_SHADER), f_sh = glCreateShader(GL_FRAGMENT_SHADER);
    long v_sz, f_sz;
    const char *v_sh_src = readfile("game_assets/shaders/test.vert", &v_sz), *f_sh_src = readfile("game_assets/shaders/test.frag", &f_sz);
    if (!v_sh_src || !f_sh_src) {
        SDL_Log("Failed to read shaders");
        SDL_Quit();
        return 1;
    }

    GLint v_sz_gl = v_sz, f_sz_gl = f_sz;
    glShaderSource(v_sh, 1, &v_sh_src, &v_sz_gl);
    glShaderSource(f_sh, 1, &f_sh_src, &f_sz_gl);

    GLsizei infoLog;
    char info[1024];
    
    glCompileShader(v_sh);
    glGetShaderInfoLog(v_sh, sizeof(info), &infoLog, info);
    SDL_Log("shader log: %s", info);
    
    glCompileShader(f_sh);
    glGetShaderInfoLog(f_sh, sizeof(info), &infoLog, info);
    SDL_Log("shader log: %s", info);

    GLuint prog = glCreateProgram();
    glAttachShader(prog, v_sh);
    glAttachShader(prog, f_sh);
    glLinkProgram(prog);
    glGetProgramInfoLog(prog, sizeof(info), &infoLog, info);
    SDL_Log("program log: %s", info);

    glUseProgram(prog);
    GLint mvp_loc = glGetUniformLocation(prog, "mvp");

    float left = 0.0;
    float right = 800.0;
    float top = 0.0;
    float bottom = 600.0;
    float near = 0.0;
    float far = 100.0;
    float width_inv = 1.0 / (right - left);
    float height_inv = 1.0 / (top - bottom);
    float depth_inv = 1.0 / (far - near);
    float xx = width_inv + width_inv;
    float yy = height_inv + height_inv;
    float zz = 2.0 * depth_inv;
    float tx = -(left + right) * width_inv;
    float ty = -(top + bottom) * height_inv;
    float tz = -(far + near) * depth_inv;
    float mvp_val[] = {
        xx, 0.0, 0.0, 0.0,
        0.0, yy, 0.0, 0.0,
        0.0, 0.0, zz, 0.0,
        tx, ty, tz, 1.0,
    };

    float triangle_data[] = {
        0.0, 0.0,
        32.0, 0.0,
        0.0, 32.0,
        //////////
        32.0, 0.0,
        0.0, 32.0,
        32.0, 32.0,
        //////////////////
        0.0, 256.0,
        800.0, 256.0,
        0.0, 256.0+32.0,
        //////////
        800.0, 256.0,
        0.0, 256.0+32.0,
        800.0, 256.0+32.0,
        //////////////////
        400.0, 0.0,
        400+32.0, 0.0,
        400.0, 256.0,
        //////////
        400+32.0, 0.0,
        400.0, 256.0,
        400.0+32.0, 256.0,
    };
    rect_t lrects[] = {
        {.x = 0.0, .y = 256.0, .w = 800.0, .h = 32.0},
        {.x = 400.0, .y = 0.0, .w = 32.0, .h = 256.0},
    };
    rect_t prect = {.x = 0.0, .y = 0.0, .w = 32.0, .h = 32.0};

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle_data), triangle_data, GL_STREAM_DRAW);

    bool running = true;
    Uint64 start = SDL_GetTicksNS(), end = start;
    while (running) {
        SDL_Event event;

        vec2 move_dir = VEC2(0.0, 0.0);
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    running = false;
                    break;

                case SDL_EVENT_KEY_DOWN:
                    if (event.key.key == SDLK_ESCAPE)
                        running = false;
                    switch (event.key.scancode) {
                        case SDL_SCANCODE_W: move_dir.y -= 1.0; break;
                        case SDL_SCANCODE_A: move_dir.x -= 1.0; break;
                        case SDL_SCANCODE_S: move_dir.y += 1.0; break;
                        case SDL_SCANCODE_D: move_dir.x += 1.0; break;
                        default: break;
                    }
                    break;
            }
        }

        //SDL_GetMouseState(&prect.x, &prect.y);
        /*
        for (int i = 0; i < sizeof(lrects)/sizeof(lrects[0]); i++) {
            if (rect_ovlp(&prect, &lrects[i])) {
                SDL_Log("ovlp: %d", i);
            }
        }
        */
    
        float dt = (float)(end - start) / 1e9f;
        move_rect(&prect, lrects, 2, move_dir, 500*dt);
        /*
        float dy = 100*sinf(2.0 * t*M_PIf);
        */
        float triangle_data2[] = {
            prect.x, prect.y,
            prect.x+prect.w, prect.y,
            prect.x, prect.y+prect.h,
            //////////
            prect.x+prect.w, prect.y,
            prect.x, prect.y+prect.h,
            prect.x+prect.w, prect.y+prect.h,
        };
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(triangle_data2), triangle_data2);

        glClear(GL_COLOR_BUFFER_BIT);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2*sizeof(float), 0);
        glUniformMatrix4fv(mvp_loc, 1, GL_FALSE, mvp_val);
        glDrawArrays(GL_TRIANGLES, 0, 18);
        SDL_GL_SwapWindow(wnd);

        start = end;
        end = SDL_GetTicksNS();
    }

    SDL_GL_DestroyContext(glctx);
    SDL_DestroyWindow(wnd);
    SDL_Quit();

    return 0;
}

