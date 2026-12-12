#include <SDL3/SDL.h>
#include <stdbool.h>
#include <glad/gl.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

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
    };

    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangle_data), triangle_data, GL_STREAM_DRAW);

    bool running = true;
    Uint64 start = SDL_GetTicksNS(), end = start;
    float t = 0.0;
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
                    break;
            }
        }
    
        float dt = (float)(end - start) / 1e9f;
        t += dt;
        /*
        float dy = 100*sinf(2.0 * t*M_PIf);
        float triangle_data2[] = {
            250.0, 200.0 + dy,
            100.0, 400.0 + dy,
            400.0, 400.0 + dy,
        };
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(triangle_data2), triangle_data2);
        */

        glClear(GL_COLOR_BUFFER_BIT);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2*sizeof(float), 0);
        glUniformMatrix4fv(mvp_loc, 1, GL_FALSE, mvp_val);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        SDL_GL_SwapWindow(wnd);

        start = end;
        end = SDL_GetTicksNS();
    }

    SDL_GL_DestroyContext(glctx);
    SDL_DestroyWindow(wnd);
    SDL_Quit();

    return 0;
}

