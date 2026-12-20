#include <SDL3/SDL.h>
#include <stdbool.h>
#include <glad/gl.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

#define EPS 0.001
#define MAX(x,y) ((x) < (y) ? (y) : (x))
#define MIN(x,y) ((x) < (y) ? (x) : (y))
#define UP (vec2){0.0, -1.0}
#define DOWN (vec2){0.0, 1.0}
#define ATTACH_RANGE 128.0f

typedef struct { float x, y; } vec2;

float vec2_dot(vec2 v1, vec2 v2) {
    return v1.x*v2.x + v1.y*v2.y;
}

float vec2_len(const vec2 *v) {
	return sqrtf(v->x*v->x + v->y*v->y);
}

float vec2_dist(const vec2 *a, const vec2 *b) {
	vec2 tmp = {a->x-b->x,a->y-b->y};
	return vec2_len(&tmp);
}

float vec2_normize(vec2 *v) {
    float res = vec2_len(v);
    if (res < EPS) return res;
    v->x /= res;
    v->y /= res;
    return res;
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

bool rect_has_point(const rect_t *r, vec2 o) {
    return (r->x-EPS <= o.x) && (o.x <= r->x+r->w+EPS) &&
           (r->y-EPS <= o.y) && (o.y <= r->y+r->h+EPS);
}

vec2 rect_point_toi(vec2 o, vec2 d, const rect_t *r, vec2 *np) {
    float t_enter = -INFINITY, t_exit = INFINITY;
    
    if (fabsf(d.x) > EPS) {
        vec2 nx = {};
        float tx_enter = -INFINITY, tx_exit = INFINITY;
        float tx_low = (r->x - o.x) / d.x;
        float tx_high = (r->x+r->w - o.x) / d.x;
        if (tx_low < tx_high) {
            tx_enter = tx_low;
            tx_exit = tx_high;
			nx = (vec2){-1.0,0.0};
        } else {
            tx_enter = tx_high;
            tx_exit = tx_low;
			nx = (vec2){1.0, 0.0};
        }

        if (tx_enter > t_enter) {
            t_enter = tx_enter;
            *np = nx;
        }
        t_exit = MIN(t_exit, tx_exit);
    } else if (o.x < r->x || r->x+r->w < o.x) {
        return (vec2){-INFINITY, INFINITY};
    }

    if (fabsf(d.y) > EPS) {
        vec2 ny = {};
        float ty_enter = -INFINITY, ty_exit = INFINITY;
        float ty_low = (r->y - o.y) / d.y;
        float ty_high = (r->y+r->h - o.y) / d.y;
        if (ty_low < ty_high) {
            ty_enter = ty_low;
            ty_exit = ty_high;
			ny = (vec2){0.0, -1.0};
        } else {
            ty_enter = ty_high;
            ty_exit = ty_low;
			ny = (vec2){0.0, 1.0};
        }
        
        if (ty_enter > t_enter) {
            t_enter = ty_enter;
            *np = ny;
        }
        t_exit = MIN(t_exit, ty_exit);
    } else if (o.y < r->y || r->y+r->h < o.y) {
        return (vec2){-INFINITY, INFINITY};
    }

    return (vec2){t_enter, t_exit};
}

vec2 rect_toi(const rect_t *m, rect_t *c, vec2 d, vec2 *np) {
    float ha_w = m->w/2.0, ha_h = m->h/2.0;
    rect_t ec = { 
        .x = c->x - ha_w,
        .y = c->y - ha_h,
        .w = c->w + m->w,
        .h = c->h + m->h,
    };
    vec2 o = {m->x+ha_w, m->y+ha_h};
    return rect_point_toi(o, d, &ec, np);
}

float rects_toi(const rect_t *m, size_t ncs, rect_t cs[ncs], vec2 mdir, vec2 *otnv) {
    float tmax = INFINITY;
    vec2 nv, toi, tnv = {};
    for (size_t i = 0; i < ncs; i++) {
        toi = rect_toi(m, &cs[i], mdir, &nv);

        if (toi.x >= toi.y || toi.x < 0.0) continue;
        toi.x -= 0.01;
        if (toi.x <= tmax) {
            tmax = toi.x;
            tnv = nv;
        }
    }
    if (otnv) *otnv = tnv;
    return tmax;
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

typedef enum {
    PS_PLATFORMER = 0,
    PS_SWING = 1,
} player_state_t;

typedef struct {
	vec2 at;
    float at_len;
    player_state_t state;
    rect_t rect;
    vec2 speed;
    bool gnded;
    int gnded_disable;
} player_t;

bool move_player(player_t *p, size_t ncs, rect_t cs[ncs], float dt) {
	vec2 mdir = {p->speed.x*dt, p->speed.y*dt};
	float dist = vec2_normize(&mdir);
	if (dist <= EPS) return false;

    float dot;
    bool tot_collide = false;
	vec2 nv = {};
		
	if (p->state == PS_SWING) {
		vec2 atr = {
			(p->rect.x + p->rect.w/2.0) - p->at.x, 
			(p->rect.y + p->rect.h/2.0) - p->at.y,
		};
		float at_dist = vec2_normize(&atr);
		if (at_dist > p->at_len) {
			dot = vec2_dot(atr, mdir);
			dot = dot > 0 ? dot : 0.0;
			mdir.x -= atr.x*dot;
			mdir.y -= atr.y*dot;
			
			dot = vec2_dot(atr, p->speed);
			dot = dot > 0 ? dot : 0.0;
			p->speed.x -= atr.x*dot;
			p->speed.y -= atr.y*dot;
		}
	}

	for (int k = 0; k < 15 && dist > EPS; k++) {
        float t_max = rects_toi(&p->rect, ncs, cs, mdir, &nv);
        bool collide = t_max < INFINITY && t_max < dist;
        t_max = MIN(t_max, dist);
        
		p->rect.x += mdir.x*t_max;
        p->rect.y += mdir.y*t_max;
        dist -= t_max;
        tot_collide = tot_collide || collide;
		if (!collide) continue;

		dot = vec2_dot(nv, mdir);
		dot = dot < 0 ? dot : 0.0;
		mdir.x -= nv.x*dot;
		mdir.y -= nv.y*dot;

		dot = vec2_dot(nv, p->speed);
		dot = dot < 0 ? dot : 0.0;
		p->speed.x -= nv.x*dot;
		p->speed.y -= nv.y*dot;
    }
    return tot_collide;
}

void make_rect_vertices(const rect_t *r, float *out) {
	out[0 ] = r->x; 		out[1 ] = r->y;
	out[2 ] = r->x+r->w; 	out[3 ] = r->y;
	out[4 ] = r->x; 		out[5 ] = r->y+r->h;
	//////////
	out[6 ] = r->x+r->w; 	out[7 ] = r->y;
	out[8 ] = r->x;			out[9 ] = r->y+r->h;
	out[10] = r->x+r->w; 	out[11] = r->y+r->h;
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
    
	rect_t lrects[] = {
        {.x = 0.0, .y = 256.0, .w = 800.0, .h = 32.0},
        //{.x = 400.0, .y = 0.0, .w = 32.0, .h = 256.0},
        //{.x = 128.0, .y = 128.0, .w = 800.0-128.0, .h = 32.0},
    };
    size_t nlrects = sizeof(lrects)/sizeof(lrects[0]);

	vec2 atps[] = {
		{0.0, 32.0},
		{416.0, 32.0},
	};
	size_t natps = sizeof(atps)/sizeof(atps[0]);

    float triangle_data[(natps+nlrects+1)*12]; 
	for (size_t i = 0; i < nlrects; i++) make_rect_vertices(&lrects[i], &triangle_data[(i+1)*12]);
	for (size_t i = 0; i < natps; i++) {
		vec2 at = atps[i];
		rect_t r = {.x = at.x-16.0, .y=at.y-16.0, .w=32.0, .h=32.0};
		make_rect_vertices(&r, &triangle_data[(1+nlrects+i)*12]);
	}

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle_data), triangle_data, GL_STREAM_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2*sizeof(float), 0);

    bool keydown[2] = {false, false};
    bool running = true;
    Uint64 start = SDL_GetTicksNS(), end = start;
    player_t p = {
        .rect = {.x = 0.0, .y = 0.0, .w = 32.0, .h = 32.0},
        .gnded = false, 
        .gnded_disable = 0, 
        .speed = {} 
    };

    p.state = PS_SWING;
    p.at.x = 416.0;
    p.at.y = 32.0;
    p.at_len = 128.0;
    p.rect.x = p.at.x + cosf(0.0)*p.at_len + -16.0;
    p.rect.y = p.at.y + sinf(0.0)*p.at_len + -16.0;

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    running = false;
                    break;

                case SDL_EVENT_KEY_DOWN:
                    if (event.key.key == SDLK_ESCAPE)
                        running = false;
                    switch (event.key.scancode) {
                        case SDL_SCANCODE_A: keydown[0] = true; break;
                        case SDL_SCANCODE_D: keydown[1] = true; break;
                        case SDL_SCANCODE_W: 
                            if (p.gnded && !p.gnded_disable) {
                                p.speed.y = -300.0;
                                p.gnded_disable = 15;
                                p.gnded = false;
                            }
                            break;
                        default: break;
                    }
                    break;
                case SDL_EVENT_KEY_UP:
                    switch (event.key.scancode) {
                        case SDL_SCANCODE_A: keydown[0] = false; break;
                        case SDL_SCANCODE_D: keydown[1] = false; break;
                        default: break;
                    }
                    break;
            }
        }
        
        vec2 mpos = {};
        SDL_MouseButtonFlags mflags = SDL_GetMouseState(&mpos.x, &mpos.y);
        if (mflags & SDL_BUTTON_MASK(SDL_BUTTON_LEFT)) {
			if (p.state == PS_PLATFORMER) {
				vec2 pcenter = {p.rect.x+p.rect.w/2.0, p.rect.y+p.rect.h/2.0};
				size_t atpidx;
				for (atpidx = 0; atpidx < natps; ++atpidx) {
					float mdist = vec2_dist(&mpos, &atps[atpidx]); 
					float pdist = vec2_dist(&pcenter, &atps[atpidx]); 
					if (pdist <= ATTACH_RANGE && mdist <= 32.0) break;
				}
				if (atpidx != natps) {
					p.at_len = ATTACH_RANGE;
					p.at = atps[atpidx];
            		p.state = PS_SWING;
				}
			} else {
            	p.state = PS_SWING;
			}
        } else {
            p.state = PS_PLATFORMER;
        }
        
        float dt = (float)(end - start) / 1e9f;

        float at_dist;
        vec2 atr = {};
        switch (p.state) {
            case PS_PLATFORMER:
                p.speed.x = 0.0;
                if (keydown[0]) p.speed.x -= 200;
                if (keydown[1]) p.speed.x += 200;
                p.speed.y += 300.0*dt;

                break;
            case PS_SWING:
                atr.x = p.at.x - (p.rect.x+16.0);
                atr.y = p.at.y - (p.rect.y+16.0);
                at_dist = vec2_normize(&atr);
                if (at_dist > p.at_len) {
                    p.speed.x += atr.x*(at_dist - p.at_len)*16.0;
                    p.speed.y += atr.y*(at_dist - p.at_len)*16.0;
                    p.speed.x -= 0.6*p.speed.x*dt;
                    p.speed.y -= 0.6*p.speed.y*dt;
                }
                if (keydown[0]) p.speed.x -= 400*dt;
                if (keydown[1]) p.speed.x += 400*dt;
                p.speed.y += 1000.0*dt;
                break;
        }

        move_player(&p, nlrects, lrects, dt);

        if (p.state == PS_PLATFORMER) {
            if (!p.gnded_disable) {
                p.gnded = rects_toi(&p.rect, nlrects, lrects, DOWN, NULL) < 2.0;
            }
            if (p.gnded_disable > 0) p.gnded_disable--;
        }

        float triangle_data2[12];
		make_rect_vertices(&p.rect, triangle_data2);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(triangle_data2), triangle_data2);

        glClear(GL_COLOR_BUFFER_BIT);
        glUniformMatrix4fv(mvp_loc, 1, GL_FALSE, mvp_val);
        glDrawArrays(GL_TRIANGLES, 0, sizeof(triangle_data)/(sizeof(triangle_data[0])*2));
        SDL_GL_SwapWindow(wnd);

        start = end;
        end = SDL_GetTicksNS();
    }

    SDL_GL_DestroyContext(glctx);
    SDL_DestroyWindow(wnd);
    SDL_Quit();

    return 0;
}

