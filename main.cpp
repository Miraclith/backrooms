#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <set>
#include <stdexcept>
#include <vector>

using glm::vec3;
using Cell=std::pair<int,int>;
constexpr float tile=4, ceiling=3.1f, radius=.24f;
const Cell directions[]={{1,0},{0,1},{-1,0},{0,-1}};

struct Layout {
    std::set<Cell> cells{{0,0}};
    std::vector<vec3> views;
    std::vector<vec3> headings;

    explicit Layout(unsigned seed){
        std::mt19937 random(seed);
        int x=0,z=0;
        for(int leg=0;leg<8;++leg){
            int length=3+random()%3;
            auto [dx,dz]=directions[leg%2];
            if(leg==2 || leg==5){
                for(int b=1, end=3+random()%3;b<=end;++b)
                    cells.emplace(x+2*dx-dz*b,z+2*dz-dx*b);
            }
            views.emplace_back((x+.5f)*tile,0,(z+.5f)*tile);
            headings.emplace_back(dx,0,dz);
            if(leg==2 || leg==5){
                views.emplace_back((x+2*dx+.5f)*tile,0,(z+2*dz+.5f)*tile);
                headings.emplace_back(-dz,0,-dx);
            }
            for(int i=0;i<length;++i){
                x+=dx; z+=dz;
                cells.emplace(x,z);
            }
        }
    }

    float height(float x) const {return -.16f*std::clamp(x-tile,0.f,2*tile);}

    bool contains(float x,float z) const {
        return cells.count({int(std::floor(x/tile)),int(std::floor(z/tile))})!=0;
    }

    bool allows(float x,float z) const {
        for(float dx:{-radius,radius})
            for(float dz:{-radius,radius})
                if(!contains(x+dx,z+dz)) return false;
        return true;
    }
};

struct Vertex {vec3 p,n; float kind;};
using Mesh=std::vector<Vertex>;

void tri(Mesh& mesh,vec3 a,vec3 b,vec3 c,vec3 n,float material){
    for(vec3 p:{a,b,c}) mesh.push_back({p,n,material});
}

void quad(Mesh& mesh,vec3 a,vec3 b,vec3 c,vec3 d,vec3 n,float material){
    tri(mesh,a,b,c,n,material);
    tri(mesh,a,c,d,n,material);
}

void geometry(const Layout& layout,Mesh& scene,Mesh& map,std::vector<vec3>& lamps){
    for(auto [i,j]:layout.cells){
        float x=i*tile,z=j*tile;
        vec3 a{x,layout.height(x),z},b{x+tile,layout.height(x+tile),z};
        vec3 d=a+vec3(0,0,tile),c=b+vec3(0,0,tile),up{0,ceiling,0};
        vec3 slope=glm::normalize(glm::cross(d-a,b-a));
        quad(scene,a,b,c,d,slope,1);
        quad(scene,a+up,b+up,c+up,d+up,-slope,2);
        vec3 corners[]={b,c,d,a,b};
        for(int side=0;side<4;++side){
            auto [dx,dz]=directions[side];
            if(layout.cells.count({i+dx,j+dz})) continue;
            vec3 start=corners[side],end=corners[side+1];
            quad(scene,start,end,end+up,start+up,vec3(-dx,0,-dz),0);
        }
        if((i+2*j)%3!=2){
            float centerX=x+tile*.5f,centerZ=z+tile*.5f;
            vec3 light{centerX,layout.height(centerX)+ceiling-.21f,centerZ};
            lamps.push_back(light);
            auto panel=[&](float dx,float dz){
                return vec3(centerX+dx,layout.height(centerX+dx)+ceiling-.035f,centerZ+dz);
            };
            quad(scene,panel(-.58f,-.32f),panel(.58f,-.32f),panel(.58f,.32f),panel(-.58f,.32f),{0,-1,0},3);
        }
        quad(map,{x,0,z},{x+tile,0,z},{x+tile,0,z+tile},{x,0,z+tile},{0,1,0},4);
    }
}

void box(Mesh& mesh,vec3 center,vec3 half){
    for(int axis=0;axis<3;++axis){
        vec3 a(0),b(0);
        a[(axis+1)%3]=half[(axis+1)%3];
        b[(axis+2)%3]=half[(axis+2)%3];
        for(float sign:{-1.f,1.f}){
            vec3 n(0);
            n[axis]=sign;
            vec3 face=center+n*half[axis];
            quad(mesh,face-a-b,face+a-b,face+a+b,face-a+b,n,7);
        }
    }
}

struct Figure {
    static constexpr float hidingDistance=3.f;
    vec3 junction, retreat;
    float distance=0;
    bool retreating=false;

    void update(vec3 eye,float dt){
        vec3 offset=eye-junction;
        offset.y=0;
        retreating |= glm::length(offset)<6.5f;
        if(retreating) distance=std::min(hidingDistance,distance+2.8f*dt);
    }

    bool visible() const {return distance<hidingDistance;}

    void append(Mesh& mesh,const Layout& layout) const {
        if(!visible()) return;
        vec3 feet=junction+retreat*distance;
        feet.y=layout.height(feet.x);
        vec3 facing=retreating?retreat:vec3(-retreat.z,0,retreat.x);
        vec3 side{-facing.z,0,facing.x};
        float swing=retreating?std::sin(distance*6.f)*.17f:0.f;
        auto part=[&](float y,float lateral,float stride,float width,float height,float depth){
            vec3 half=glm::abs(side)*width+glm::abs(facing)*depth+vec3(0,height,0);
            box(mesh,feet+vec3(0,y,0)+side*lateral+facing*stride,half);
        };
        part(1.66f,0,0,.12f,.15f,.12f);
        part(1.25f,0,0,.22f,.27f,.13f);
        for(float sign:{-1.f,1.f}){
            part(.48f,sign*.106f,sign*swing,.085f,.46f,.09f);
            part(1.14f,sign*.275f,-sign*swing,.055f,.28f,.07f);
        }
    }
};
std::FILE* openShader(const char* executable,const std::string& file){
#ifdef _WIN32
    std::wstring path(MAX_PATH,L'\0');
    for(;;){
        DWORD length=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if(!length) throw std::runtime_error("Could not locate the executable.");
        if(length<path.size()){
            path.resize(length);
            break;
        }
        path.resize(path.size()*2);
    }
    path.resize(path.find_last_of(L"\\/")+1);
    path+=L"shaders\\";
    path.append(file.begin(),file.end());
    return _wfopen(path.c_str(),L"rb");
#else
    std::string path=executable;
    path.resize(path.find_last_of('/')+1);
    return std::fopen((path+"shaders/"+file).c_str(),"rb");
#endif
}

GLuint shader(GLenum type,const char* executable,const std::string& file){
    std::unique_ptr<std::FILE,decltype(&std::fclose)> input(openShader(executable,file),&std::fclose);
    if(!input) throw std::runtime_error("Missing shaders/"+file+
        ". Extract the entire project and keep the shaders folder next to backrooms.exe.");
    std::string source;
    char block[4096];
    while(size_t count=std::fread(block,1,sizeof block,input.get()))
        source.append(block,count);
    if(std::ferror(input.get())) throw std::runtime_error("Could not read shader: "+file);
    const char* code=source.c_str();
    GLuint id=glCreateShader(type);
    glShaderSource(id,1,&code,nullptr);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
    if(!ok){
        char log[2048]{};
        glGetShaderInfoLog(id,sizeof(log),nullptr,log);
        throw std::runtime_error(log);
    }
    return id;
}

void draw(GLuint vbo,const Mesh& mesh){
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,mesh.size()*sizeof(Vertex),mesh.data(),GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES,0,GLsizei(mesh.size()));
}

void capture(int number,int width,int height){
    std::vector<unsigned char> pixels(width*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    std::ofstream out("screenshots/"+std::to_string(number)+".ppm",std::ios::binary);
    out<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(int y=height-1;y>=0;--y)
        out.write(reinterpret_cast<const char*>(pixels.data()+y*width*3),width*3);
    if(!out) throw std::runtime_error("Screenshot write failed");
}

unsigned startupSeed(){
    const auto time=static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::seed_seq entropy{std::random_device{}(),static_cast<unsigned>(time),
                          static_cast<unsigned>(time>>32)};
    unsigned seed;
    entropy.generate(&seed,&seed+1);
    return seed;
}

int run(const char* executable,const std::string& mode,const std::string& seedText) try {
    const bool screenshots=mode=="--capture";
    const bool selfTest=mode=="--self-test";
    if(selfTest){
        for(unsigned seed=0;seed<1000;++seed){
            Layout level(seed);
            std::set<Cell> visited{{0,0}};
            std::vector<Cell> queue{{0,0}};
            bool branch=false;
            for(size_t front=0;front<queue.size();++front){
                auto [x,z]=queue[front];
                int degree=0;
                for(auto [dx,dz]:directions){
                    if(!level.cells.count({x+dx,z+dz})) continue;
                    ++degree;
                    if(visited.emplace(x+dx,z+dz).second) queue.emplace_back(x+dx,z+dz);
                    if(!level.allows((x+.5f+.5f*dx)*tile,(z+.5f+.5f*dz)*tile)) return 2;
                }
                branch|=degree>=3;
                if(!level.allows((x+.5f)*tile,(z+.5f)*tile)) return 3;
            }
            if(!branch || visited!=level.cells || level.views.size()<6 ||
               level.allows(radius*.5f,2) || level.height(4)<=level.height(12)) return 4;
        }
        Layout sample(4128);
        Figure figure{sample.views[3],sample.headings[3]};
        figure.update(figure.junction-figure.retreat*10.f,.05f);
        if(figure.retreating || figure.distance!=0 || !figure.visible()) return 5;
        figure.update(figure.junction,.05f);
        if(!figure.retreating || !figure.visible()) return 6;
        for(int i=0;i<100;++i){
            figure.update(figure.junction,.05f);
            vec3 feet=figure.junction+figure.retreat*figure.distance;
            if(!sample.allows(feet.x,feet.z)) return 7;
        }
        Mesh hidden;
        figure.append(hidden,sample);
        if(figure.visible() || !hidden.empty()) return 8;
        std::cout<<"Figure retreat checks passed\n";
        std::cout<<"1000 layouts passed connectivity, branch, slope and collision checks\n";
        return 0;
    }
    const unsigned seed=!seedText.empty()?std::stoul(seedText):screenshots?4128:startupSeed();
    Layout layout(seed);
    auto glfwError=[](const char* message){
        const char* details=nullptr;
        glfwGetError(&details);
        return std::runtime_error(std::string(message)+(details?std::string("\n")+details:""));
    };
    if(!glfwInit()) throw glfwError("GLFW initialization failed.");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    if(screenshots) glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    GLFWwindow* window=glfwCreateWindow(1200,750,"Backrooms",nullptr,nullptr);
    if(!window) throw glfwError("Could not open an OpenGL 3.3 window.");
    glfwMakeContextCurrent(window);
    if(!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
        throw std::runtime_error("GLAD initialization failed");
    glfwSwapInterval(screenshots?0:1);
    if(!screenshots) glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);

    GLuint program=glCreateProgram();
    GLuint vs=shader(GL_VERTEX_SHADER,executable,"scene.vert");
    GLuint fs=shader(GL_FRAGMENT_SHADER,executable,"scene.frag");
    glAttachShader(program,vs);
    glAttachShader(program,fs);
    glLinkProgram(program);
    GLint linked;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){
        char log[2048]{};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        throw std::runtime_error(log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    glUseProgram(program);
    auto uniform=[&](const char* name){return glGetUniformLocation(program,name);};

    Mesh scene,map;
    std::vector<vec3> lamps;
    geometry(layout,scene,map,lamps);
    Figure figure{layout.views[3],layout.headings[3]};
    Mesh figureMesh;
    GLuint vao,vbo;
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    for(GLuint attribute=0;attribute<3;++attribute){
        glEnableVertexAttribArray(attribute);
        size_t offsets[]={offsetof(Vertex,p),offsetof(Vertex,n),offsetof(Vertex,kind)};
        glVertexAttribPointer(attribute,attribute==2?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),
                              reinterpret_cast<void*>(offsets[attribute]));
    }

    vec3 eye=layout.views.front(),direction{1,0,0};
    float yaw=0,pitch=0;
    double oldX,oldY;
    glfwGetCursorPos(window,&oldX,&oldY);
    double last=glfwGetTime(),lastTitle=last;
    int frames=0,shot=0;
    if(screenshots){
#ifdef _WIN32
        _mkdir("screenshots");
#else
        mkdir("screenshots",0755);
#endif
    }
    while(!glfwWindowShouldClose(window)){
        glfwPollEvents();
        double now=glfwGetTime();
        float dt=float(std::clamp(now-last,0.0,.05));
        last=now;
        if(glfwGetKey(window,GLFW_KEY_ESCAPE)==GLFW_PRESS) break;
        if(screenshots){
            eye=layout.views[shot]+layout.headings[shot]*.65f;
            vec3 heading=layout.headings[shot];
            vec3 side{-heading.z,0,heading.x};
            direction=glm::normalize(heading+side*(shot%2==0?.16f:-.18f)+
                                     vec3(0,shot==0?-.17f:-.04f,0));
        }else{
            double mx,my;
            glfwGetCursorPos(window,&mx,&my);
            yaw+=float(mx-oldX)*.0022f;
            pitch=std::clamp(pitch-float(my-oldY)*.0022f,-1.46f,1.46f);
            oldX=mx;
            oldY=my;
            vec3 forward{std::cos(yaw),0,std::sin(yaw)},right{-forward.z,0,forward.x};
            direction=forward*std::cos(pitch)+vec3(0,std::sin(pitch),0);
            auto key=[&](int code){return glfwGetKey(window,code)==GLFW_PRESS?1.f:0.f;};
            vec3 velocity=(key(GLFW_KEY_W)-key(GLFW_KEY_S))*forward+
                          (key(GLFW_KEY_D)-key(GLFW_KEY_A))*right;
            if(glm::length(velocity)>0){
                vec3 step=glm::normalize(velocity)*(2.8f*dt);
                if(layout.allows(eye.x+step.x,eye.z)) eye.x+=step.x;
                if(layout.allows(eye.x,eye.z+step.z)) eye.z+=step.z;
            }
        }
        eye.y=layout.height(eye.x)+1.67f;

        int width,height;
        glfwGetFramebufferSize(window,&width,&height);
        if(width<1||height<1) continue;
        glViewport(0,0,width,height);
        glClearColor(.19f,.18f,.125f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glUniform1i(uniform("mapMode"),0);
        glUniform3fv(uniform("eye"),1,&eye.x);
        glUniform1f(uniform("time"),screenshots?float(shot)*2:float(now));
        auto closest=lamps;
        auto distance=[&](vec3 p){auto d=p-eye;return glm::dot(d,d);};
        std::sort(closest.begin(),closest.end(),[&](vec3 a,vec3 b){return distance(a)<distance(b);});
        int count=std::min(24,int(closest.size()));
        glUniform1i(uniform("count"),count);
        glUniform3fv(uniform("lamps[0]"),count,&closest.front().x);
        auto transform=glm::perspective(glm::radians(69.f),float(width)/height,.06f,200.f)*
                       glm::lookAt(eye,eye+direction,vec3(0,1,0));
        glUniformMatrix4fv(uniform("transform"),1,GL_FALSE,&transform[0][0]);
        draw(vbo,scene);
        if(!screenshots) figure.update(eye,dt);
        figureMesh.clear();
        figure.append(figureMesh,layout);
        draw(vbo,figureMesh);

        const int size=std::max(1,std::min({220,width/3,height/3}));
        glViewport(width-size-12,height-size-12,size,size);
        glDisable(GL_DEPTH_TEST);
        glUniform1i(uniform("mapMode"),1);
        vec3 center{eye.x,0,eye.z};
        transform=glm::ortho(-13.f,13.f,-13.f,13.f,.1f,40.f)*
                  glm::lookAt(center+vec3(0,20,0),center,vec3(0,0,-1));
        glUniformMatrix4fv(uniform("transform"),1,GL_FALSE,&transform[0][0]);
        Mesh overlay;
        quad(overlay,center+vec3(-13,0,-13),center+vec3(13,0,-13),
             center+vec3(13,0,13),center+vec3(-13,0,13),{0,1,0},6);
        overlay.insert(overlay.end(),map.begin(),map.end());
        vec3 face=glm::normalize(vec3(direction.x,0,direction.z)), side{-face.z,0,face.x};
        tri(overlay,center+.9f*face,center-.5f*face+.48f*side,
            center-.5f*face-.48f*side,{0,1,0},5);
        draw(vbo,overlay);

        if(screenshots){
            capture(++shot,width,height);
            if(shot==int(layout.views.size())) break;
        }
        glfwSwapBuffers(window);
        ++frames;
        if(now-lastTitle>=.4){
            char title[180];
            std::snprintf(title,sizeof(title),"Backrooms | %.0f FPS | (%.2f, %.2f, %.2f) | seed %u",
                          frames/(now-lastTitle),eye.x,eye.y,eye.z,seed);
            glfwSetWindowTitle(window,title);
            frames=0;
            lastTitle=now;
        }
    }
    glDeleteBuffers(1,&vbo);
    glDeleteVertexArrays(1,&vao);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';
    glfwTerminate();
#ifdef _WIN32
    if(mode.empty()) MessageBoxA(nullptr,error.what(),"Backrooms startup error",MB_OK|MB_ICONERROR);
#endif
    return 1;
}

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    int argc=0;
    LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv){
        MessageBoxA(nullptr,"Could not read the command line.","Backrooms startup error",MB_OK|MB_ICONERROR);
        return 1;
    }
    // The only supported arguments are ASCII switches and a numeric seed.
    const std::wstring mode=argc>1?argv[1]:L"";
    const std::wstring seed=argc>2?argv[2]:L"";
    LocalFree(argv);
    return run(nullptr,std::string(mode.begin(),mode.end()),std::string(seed.begin(),seed.end()));
}
#else
int main(int argc,char** argv){
    return run(argv[0],argc>1?argv[1]:"",argc>2?argv[2]:"");
}
#endif





