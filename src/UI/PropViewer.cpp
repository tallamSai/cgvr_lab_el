#include "UI/PropViewer.hpp"
#include "UI/Telemetry.hpp"
#include "Levels/Level.hpp"
#include "Assets/Images.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Renderer/Preview.hpp"
#include "Renderer/Pipeline.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image_write.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <cstdio>
#include <stdexcept>

namespace rs {
namespace {
class ContactSheet {
    int width, height, rowHeight;
    std::vector<unsigned char> tile, pixels;
    Image font;
public:
    ContactSheet(int w,int h,const fs::path &root):width(w),height(h),rowHeight(h+24),
        tile(w*h*3),pixels(3*w*2*rowHeight*3,18),font(readImage(root/"assets/ui/edit-font.png",false,false)) {}
    void capture(int index,const std::string &caption){
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,tile.data());
        glPixelStorei(GL_PACK_ALIGNMENT,4);
        const int left=index%3*width, top=index/3*rowHeight, stride=3*width;
        for(int y=0;y<height;++y)
            std::copy_n(tile.data()+3*width*(height-1-y),3*width,pixels.data()+3*((top+y)*stride+left));
        for(int y=height;y<rowHeight;++y)
            std::fill_n(pixels.data()+3*((top+y)*stride+left),width*3,18);
        int cursor=left+8, cw=font.width/16,ch=font.height/6;
        for(unsigned char c:caption){
            if(cursor+cw>=left+width)break;
            const int g=c-32;
            for(int y=0;y<ch && y<21;++y)for(int x=0;x<cw;++x){
                const int alpha=font.bytes[4*((g/16*ch+y)*font.width+(g%16*cw+x))];
                auto *rgb=pixels.data()+3*((top+height+2+y)*stride+cursor+x);
                for(int k=0;k<3;++k)rgb[k]=18+alpha*(k?212:169)/255;
            }
            cursor+=cw;
        }
    }
    void save(const fs::path &path){
        stbi_flip_vertically_on_write(0);
        stbi_write_png_compression_level=2;
        if(!stbi_write_png(path.string().c_str(),width*3,rowHeight*2,3,pixels.data(),width*9))
            throw std::runtime_error("Cannot write "+path.string());
    }
};
}
void runPropViewer(const fs::path &root,GLFWwindow *window,bool sheets){
    auto scene=loadPropStudio(root/"assets");
    auto catalog=std::move(scene.viewItems);
    if(catalog.empty())throw std::runtime_error("Prop catalogue is empty");
    GeometryLab lab;lab.load(scene);
    Pipeline pipeline(root);pipeline.load(scene.lighting,root);
    Preview preview(root/"shaders");preview.upload(std::move(scene));
    Telemetry ui(window);
    auto &s=ui.settings;
    s.governor=s.fog=s.glass=s.ssr=s.autoExposure=s.grain=s.aberration=false;
    s.fov=39;
    glfwSwapInterval(sheets?0:1);
    int w,h;glfwGetFramebufferSize(window,&w,&h);
    std::optional<ContactSheet> sheet;
    if(sheets)sheet.emplace(w,h,root);
    const fs::path output=root/"screenshots/props";
    if(sheets)fs::create_directories(output);
    int index=0, tile=0, previous=-1, displayed=-1;
    bool open=false,dragging=false;
    std::array<bool,GLFW_KEY_LAST+1> held{};
    auto tapped=[&](int key){bool down=glfwGetKey(window,key)==GLFW_PRESS;
        bool edge=down&&!held[key];held[key]=down;return edge;};
    double lastX=0,lastY=0,time=glfwGetTime();
    float yaw=.46f,pitch=.22f,zoom=1.f;
    while(!glfwWindowShouldClose(window)){
        glfwPollEvents();
        double now=glfwGetTime();float dt=float(std::min(.1,now-time));time=now;
        if(!sheets){
            if(tapped(GLFW_KEY_ESCAPE))break;
            int n=int(catalog.size());
            index=(index+n+int(tapped(GLFW_KEY_RIGHT))-int(tapped(GLFW_KEY_LEFT)))%n;
            if(tapped(GLFW_KEY_Q))tile=0;
            for(int k=1;k<=4;++k)if(tapped(GLFW_KEY_0+k))tile=k;
            if(tapped(GLFW_KEY_V))tile=5;
            if(tapped(GLFW_KEY_SPACE))open=!open;
            double x,y;glfwGetCursorPos(window,&x,&y);
            bool drag=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
            if(drag && dragging){yaw-=float(x-lastX)*.008f;pitch+=float(y-lastY)*.008f;}
            pitch=glm::clamp(pitch,-1.48f,1.48f);
            lastX=x;lastY=y;dragging=drag;
            zoom=glm::clamp(zoom*std::exp(dt*(glfwGetKey(window,GLFW_KEY_DOWN)-glfwGetKey(window,GLFW_KEY_UP))),.12f,3.f);
        }
        if(index!=previous){
            yaw=.46f;pitch=catalog[index].id=="bridge_bay"?.65f:.35f;
            zoom=1.f;open=false;previous=index;preview.viewerGroup=index;pipeline.refreshStudio();
        }
        const auto &item=catalog[index];
        preview.viewerBeauty=tile==5;
        s.mode=ViewMode(tile==5?0:tile);
        std::fill(lab.props.signals.begin(),lab.props.signals.end(),(sheets?tile==5:open)?1:0);
        lab.advance(sheets?1.f:dt);lab.update(preview,0);
        glfwGetFramebufferSize(window,&w,&h);
        if(w<1 || h<1){glfwWaitEventsTimeout(.05);continue;}
        glm::vec3 low,high;
        preview.studioBounds(low,high);
        glm::vec3 size=high-low,center=(high+low)*.5f;
        const glm::vec3 dir(std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch));
        // Fit all eight corners against the actual vertical and horizontal field of view.
        const auto side=glm::normalize(glm::cross(glm::vec3(0,1,0),dir)),up=glm::cross(dir,side);
        const float tangent=std::tan(glm::radians(s.fov*.5f));
        float radius=.08f;
        for(int i=0;i<8;++i){
            glm::vec3 p=size*.5f*glm::vec3(i&1?1:-1,i&2?1:-1,i&4?1:-1);
            radius=std::max(radius,glm::dot(p,dir)+std::max(std::abs(glm::dot(up,p)),std::abs(glm::dot(side,p))*h/w)/tangent);
        }
        const auto eye=center+dir*(radius*1.16f*zoom);
        pipeline.render(preview,ui,w,h,glm::lookAt(eye,center,glm::vec3(0,1,0)),eye,false);
        pipeline.finishDisplay(ui);

        if(sheets){
            sheet->capture(tile,item.id+" / "+(tile==5?"material inspection":modeNames[tile]));
            if(++tile==6){sheet->save(output/(item.id+".png"));tile=0;if(++index==int(catalog.size()))break;}
        }else if(displayed!=index*6+tile){
            displayed=index*6+tile;
            std::string title=item.id+" / "+(tile==5?"material inspection":modeNames[tile]);
            title+=" | Left/Right prop | drag orbit | Up/Down zoom | Q,1-4 modes | V material | Space actuate | Esc";
            glfwSetWindowTitle(window,title.c_str());
        }
        glfwSwapBuffers(window);
    }
    if(sheets)std::printf("Prop contact sheets: %zu in %s\n",catalog.size(),output.string().c_str());
}
}
