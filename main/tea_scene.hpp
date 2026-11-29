#pragma once
#include "tea_state.hpp"
#include <array>
#include <cstdint>
#include <initializer_list>
#include <limits>

namespace tea {
constexpr int designSize=460;
constexpr uint16_t rgb(unsigned r,unsigned g,unsigned b) {
    return static_cast<uint16_t>(((r&248)<<8)|((g&252)<<3)|(b>>3));
}
constexpr uint16_t black=0,contour=rgb(213,220,201),dim=rgb(99,116,87);
constexpr uint16_t jade=rgb(211,233,94),water=rgb(237,242,180);

struct ScreenVertex { Point point; float depth; };

class Raster {
public:
    Raster(uint16_t *pixels,uint16_t *occlusion,int width,int height):pixels(pixels),occlusion(occlusion),width(width),height(height),unit(std::min(width,height)/460.f),
        offsetX((width-460*unit)*.5f),offsetY((height-460*unit)*.5f) {}
    void clear() { std::fill_n(pixels,width*height,black); std::fill_n(occlusion,width*height,0); }
    Point pixel(Point p) const { return {offsetX+p.x*unit,offsetY+p.y*unit}; }
    void line(ScreenVertex from,ScreenVertex to,uint16_t color,float weight=1.2f,bool depthTest=true,unsigned reveal=0) {
        Point a=pixel(from.point),b=pixel(to.point);
        const float radius=std::max(.42f,weight*unit*.5f),dx=b.x-a.x,dy=b.y-a.y;
        const float length=dx*dx+dy*dy,inv=length>.001f ? 1/length : 0;
        const int left=std::max(0,int(floorf(std::min(a.x,b.x)-radius-1)));
        const int right=std::min(width-1,int(ceilf(std::max(a.x,b.x)+radius+1)));
        const int top=std::max(0,int(floorf(std::min(a.y,b.y)-radius-1)));
        const int bottom=std::min(height-1,int(ceilf(std::max(a.y,b.y)+radius+1)));
        for(int y=top;y<=bottom;++y) for(int x=left;x<=right;++x) {
            const float ax=x+.5f-a.x,ay=y+.5f-a.y,t=clamp((ax*dx+ay*dy)*inv);
            const float ex=ax-t*dx,ey=ay-t*dy,distance=ex*ex+ey*ey;
            if(distance<(radius+.55f)*(radius+.55f) &&
               (!depthTest || visible(occlusion[y*width+x],encodeDepth(mix(from.depth,to.depth,t))+8u,reveal)))
                blend(x,y,color,clamp(radius+.55f-sqrtf(distance)));
        }
    }
    // Orthographic depth interpolation. Masks establish visibility; liquid surfaces
    // share the shell geometry, so their color can be applied without rewriting depth.
    void triangle(ScreenVertex a,ScreenVertex b,ScreenVertex c,uint16_t color,bool mask,unsigned surface=0,unsigned reveal=0) {
        a.point=pixel(a.point);b.point=pixel(b.point);c.point=pixel(c.point);
        const auto edge=[](Point u,Point v,Point p){return (v.x-u.x)*(p.y-u.y)-(v.y-u.y)*(p.x-u.x);};
        float area=edge(a.point,b.point,c.point);
        if(fabsf(area)<.0001f) return;
        if(area<0) {std::swap(b,c);area=-area;}
        const int left=std::max(0,int(floorf(std::min({a.point.x,b.point.x,c.point.x}))));
        const int right=std::min(width-1,int(ceilf(std::max({a.point.x,b.point.x,c.point.x}))));
        const int top=std::max(0,int(floorf(std::min({a.point.y,b.point.y,c.point.y}))));
        const int bottom=std::min(height-1,int(ceilf(std::max({a.point.y,b.point.y,c.point.y}))));
        const float inv=1/area;
        for(int y=top;y<=bottom;++y) {
            const Point at{left+.5f,y+.5f};
            float wa=edge(b.point,c.point,at),wb=edge(c.point,a.point,at),wc=edge(a.point,b.point,at);
            for(int x=left;x<=right;++x) {
                if(wa>=-.001f && wb>=-.001f && wc>=-.001f) {
                    const uint16_t z=encodeDepth((wa*a.depth+wb*b.depth+wc*c.depth)*inv);
                    const int offset=y*width+x;
                    if(visible(occlusion[offset],unsigned(z)+(mask ? 0 : 1),reveal)) {
                        if(mask) occlusion[offset]=static_cast<uint16_t>((surface<<12)|z);
                        pixels[offset]=color;
                    }
                }
                wa-=c.point.y-b.point.y;wb-=a.point.y-c.point.y;wc-=b.point.y-a.point.y;
            }
        }
    }
    void polygon(const Point *points,unsigned count,uint16_t color) {
        if(count<3 || count>64) return;
        Point pts[64]; float low=height,high=0;
        for(unsigned i=0;i<count;++i) { pts[i]=pixel(points[i]); low=std::min(low,pts[i].y); high=std::max(high,pts[i].y); }
        for(int y=std::max(0,int(ceilf(low-.5f)));y<=std::min(height-1,int(floorf(high-.5f)));++y) {
            float xs[64]; unsigned crossings=0;
            for(unsigned i=0,j=count-1;i<count;j=i++) {
                const Point a=pts[i],b=pts[j]; const float scan=y+.5f;
                if((a.y>scan)!=(b.y>scan)) xs[crossings++]=a.x+(b.x-a.x)*(scan-a.y)/(b.y-a.y);
            }
            std::sort(xs,xs+crossings);
            for(unsigned i=1;i<crossings;i+=2) {
                const int left=std::max(0,int(ceilf(xs[i-1]-.5f))),right=std::min(width-1,int(floorf(xs[i]-.5f)));
                if(left<=right) std::fill(pixels+y*width+left,pixels+y*width+right+1,color);
            }
        }
    }
private:
    uint16_t *pixels,*occlusion; int width,height; float unit,offsetX,offsetY;
    // Retain the 16-bit buffer: 0.25-unit depth and the identity of its surface.
    static uint16_t encodeDepth(float depth) { return static_cast<uint16_t>(int(clamp(2048+depth*4,0,4095))); }
    static bool visible(uint16_t stored,unsigned depth,unsigned reveal) {
        return depth>=(stored&4095u) || (reveal && (stored>>12)==reveal);
    }
    void blend(int x,int y,uint16_t foreground,float alpha) {
        auto &background=pixels[y*width+x]; const int a=int(alpha*16+.5f),b=16-a;
        const int r=((foreground>>11)*a+(background>>11)*b)>>4;
        const int g=(((foreground>>5)&63)*a+((background>>5)&63)*b)>>4;
        const int blue=((foreground&31)*a+(background&31)*b)>>4;
        background=static_cast<uint16_t>((r<<11)|(g<<5)|blue);
    }
};

class Renderer {
public:
    Renderer(uint16_t *pixels,uint16_t *occlusion,int width,int height,const Camera &camera):raster(pixels,occlusion,width,height),
        cy(cosf(camera.yaw)),sy(sinf(camera.yaw)),cp(cosf(camera.pitch)),sp(sinf(camera.pitch)) {}
    Point project(Vec3 p) const {
        p.y-=112;
        const float horizontal=cy*p.x+sy*p.z,depth=-sy*p.x+cy*p.z;
        return {230+horizontal,245-(p.y*cp-depth*sp)};
    }
    float depth(Vec3 p) const { return p.y*sp+(-sy*p.x+cy*p.z)*cp; }
    void scene(const State &s) {
        raster.clear();
        puddle(s);
        const BodyPose cover=s.coverPose();
        if(s.phase==Phase::Brew) {
            maskVessel(Vessel::Pot,s.bodyPose(Vessel::Pot),-1);
            maskVessel(Vessel::Kettle,s.bodyPose(Vessel::Kettle));
        } else {
            maskVessel(Vessel::Cup,s.bodyPose(Vessel::Cup));
            maskVessel(Vessel::Pot,s.bodyPose(Vessel::Pot));
        }
        maskLid(cover,0,37);
        if(s.phase==Phase::Brew) {
            vessel(Vessel::Pot,s.bodyPose(Vessel::Pot),s.pot,false,0,s.potRipple,-1);
            vessel(Vessel::Kettle,s.bodyPose(Vessel::Kettle),s.kettle,true,s.slosh,{});
        } else {
            vessel(Vessel::Cup,s.bodyPose(Vessel::Cup),s.cup,false,0,s.cupRipple);
            vessel(Vessel::Pot,s.bodyPose(Vessel::Pot),s.pot,false,s.slosh,{});
        }
        lid(cover,0,37);
        waterParticles(s);
        if(s.phase==Phase::Brew) strainer(s);
    }
private:
    Raster raster;
    float cy,sy,cp,sp;
    static constexpr unsigned sides=24;
    static unsigned surface(Vessel id) { return unsigned(id)+1; }
    static const std::array<Point,48> &circle() {
        static const std::array<Point,48> points=[] {
            std::array<Point,48> result{};
            for(unsigned i=0;i<48;++i) {const float a=i*2*pi/48;result[i]={cosf(a),sinf(a)};}
            return result;
        }();
        return points;
    }
    ScreenVertex vertex(Vec3 p) const { return {project(p),depth(p)}; }
    Vec3 meshPoint(Shape body,const BodyPose &transform,unsigned row,unsigned side) const {
        const auto section=body.sections[row];const auto c=circle()[(side%sides)*2];
        return transform.at({section.radius*c.x,section.y,section.radius*c.y});
    }
    float facing(Vec3 a,Vec3 b,Vec3 c) const {
        const Vec3 u=b-a,v=c-a;
        const Vec3 normal{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        return normal.x*(-sy*cp)+normal.y*sp+normal.z*cy*cp;
    }
    template<unsigned Columns,class PointAt> void maskMesh(unsigned rows,PointAt at,unsigned owner,unsigned reveal=0) {
        for(unsigned row=0;row+1<rows;++row) for(unsigned side=0;side<Columns;++side) {
            const unsigned next=(side+1)%Columns;
            const Vec3 a=at(row,side),b=at(row,next),c=at(row+1,next),d=at(row+1,side);
            raster.triangle(vertex(a),vertex(b),vertex(c),black,true,owner,reveal);
            raster.triangle(vertex(a),vertex(c),vertex(d),black,true,owner,reveal);
        }
    }
    template<unsigned Columns,class PointAt> void wireMesh(unsigned rows,PointAt at,uint16_t color=contour,float weight=1.2f,unsigned reveal=0) {
        bool front[12][Columns]{};
        for(unsigned row=0;row+1<rows;++row) for(unsigned side=0;side<Columns;++side)
            front[row][side]=facing(at(row,side),at(row+1,side),at(row,(side+1)%Columns))>=0;
        for(unsigned row=0;row+1<rows;++row) for(unsigned side=0;side<Columns;++side) {
            if(front[row][side]!=front[row][(side+Columns-1)%Columns])
                line(at(row,side),at(row+1,side),color,weight,true,reveal);
            if(row && front[row-1][side]!=front[row][side])
                line(at(row,side),at(row,(side+1)%Columns),color,weight,true,reveal);
        }
    }
    void line(Vec3 a,Vec3 b,uint16_t color=contour,float width=1.2f,bool depthTest=true,unsigned reveal=0) {
        raster.line(vertex(a),vertex(b),color,width,depthTest,reveal);
    }
    void maskDisk(const BodyPose &transform,float y,float radius,unsigned owner,unsigned reveal=0) {
        const Vec3 center=transform.at({0,y,0});
        for(unsigned i=0;i<48;++i) {
            const auto a=circle()[i],b=circle()[(i+1)%48];
            raster.triangle(vertex(center),vertex(transform.at({a.x*radius,y,a.y*radius})),
                            vertex(transform.at({b.x*radius,y,b.y*radius})),black,true,owner,reveal);
        }
    }
    Vec3 knobPoint(const BodyPose &transform,float y,unsigned row,unsigned side) const {
        return transform.at(lidKnob(y,circle()[row*2],circle()[side*6]));
    }
    void maskLid(const BodyPose &transform,float y,float radius,unsigned owner=5) {
        const auto sections=lidSections(y,radius);const Shape body{sections.data(),4,0};
        maskMesh<sides>(4,[&](unsigned row,unsigned side){return meshPoint(body,transform,row,side);},owner);
        maskDisk(transform,y,radius,owner);
        maskDisk(transform,y+5.5f,radius*.24f,owner);
        maskMesh<8>(13,[&](unsigned row,unsigned side){return knobPoint(transform,y,row,side);},owner);
    }
    void maskVessel(Vessel id,const BodyPose &transform,float mirror=1) {
        const auto body=shape(id);
        const unsigned reveal=id==Vessel::Strainer ? surface(Vessel::Pot) : 0;
        maskMesh<sides>(body.count,[&](unsigned row,unsigned side){return meshPoint(body,transform,row,side);},surface(id),reveal);
        maskDisk(transform,0,body.sections[0].radius,surface(id),reveal);
        if(id==Vessel::Kettle) maskLid(transform,body.height()+1,31,6);
        if(id==Vessel::Pot || id==Vessel::Kettle) spout(id,transform,mirror,true,0,false,0,{});
    }
    void polygon(const Vec3 *points,unsigned count,uint16_t color) {
        if(count<3 || count>64) return;
        Point projected[64]{};
        for(unsigned i=0;i<count;++i) projected[i]=project(points[i]);
        raster.polygon(projected,count,color);
    }
    void path(std::initializer_list<Vec3> points,const BodyPose &transform,uint16_t color=contour,float width=1.2f,float mirror=1) {
        Vec3 last{}; bool first=true;
        for(auto p:points) {
            p.x*=mirror; p=transform.at(p);
            if(!first) line(last,p,color,width);
            first=false; last=p;
        }
    }
    void ring(const BodyPose &transform,float y,float radius,uint16_t color=contour,float weight=1.1f,unsigned reveal=0) {
        Vec3 points[48];
        for(unsigned i=0;i<48;++i) {const auto c=circle()[i];points[i]=transform.at({c.x*radius,y,c.y*radius});}
        for(unsigned i=0;i<48;++i) line(points[i],points[(i+1)%48],color,weight,true,reveal);
    }
    void lid(const BodyPose &transform,float y,float radius) {
        const auto sections=lidSections(y,radius);const Shape body{sections.data(),4,0};
        wireMesh<sides>(4,[&](unsigned row,unsigned side){return meshPoint(body,transform,row,side);});
        ring(transform,y,radius,contour);
        ring(transform,y+1.8f,radius*.96f,dim);
        wireMesh<8>(13,[&](unsigned row,unsigned side){return knobPoint(transform,y,row,side);},contour,1.15f);
    }
    void accessories(Vessel id,const BodyPose &transform,float mirror) {
        if(id==Vessel::Pot) {
            for(unsigned inner=0;inner<2;++inner) {
                Vec3 last{};
                for(unsigned i=0;i<=32;++i) {
                    const float a=-pi*.5f+i*pi/32;
                    const Vec3 point=transform.at({mirror*(44+cosf(a)*(inner ? 34 : 42)),40+sinf(a)*(inner ? 16 : 23),0});
                    if(i) line(last,point,contour,1.1f);
                    last=point;
                }
            }
        } else if(id==Vessel::Kettle) {
            path({{33,77,0},{60,72,0},{76,39,0},{68,34,0},{53,64,0},{33,67,0}},transform);
            path({{33,77,4},{60,72,4},{76,39,4}},transform,dim,.8f);
        }
    }
    float surfaceY(Vec3 p,float level,const BodyPose &transform,float slosh,const Ripple &ripple) const {
        return level+slosh*clamp((p.x-transform.origin.x)/60,-1,1)+ripple.energy*.65f*sinf(p.x*.1f+p.z*.08f+ripple.phase);
    }
    uint16_t liquidShade(Vec3 normal,bool clear) const {
        const float light=normal.x*(-.35f)+normal.y*.45f+normal.z*.7f;
        return clear ? rgb(16,24,16) : light>.32f ? rgb(211,230,100) : light>-.2f ? rgb(181,208,57) : rgb(143,177,40);
    }
    void wetFace(const Vec3 *quad,unsigned corners,float level,const BodyPose &transform,float slosh,const Ripple &ripple,
                 unsigned owner,uint16_t color,Vec3 *cap,unsigned &capCount) {
        Vec3 clipped[6];unsigned count=0;
        for(unsigned i=0,j=corners-1;i<corners;j=i++) {
            const float da=quad[j].y-surfaceY(quad[j],level,transform,slosh,ripple);
            const float db=quad[i].y-surfaceY(quad[i],level,transform,slosh,ripple);
            if((da<=0)!=(db<=0)) {
                const Vec3 p=quad[j]+(quad[i]-quad[j])*(da/(da-db));
                clipped[count++]=p;
                if(cap) {
                    bool duplicate=false;
                    for(unsigned k=0;k<capCount;++k) if(fabsf(cap[k].x-p.x)+fabsf(cap[k].z-p.z)<.08f) {duplicate=true;break;}
                    if(!duplicate && capCount<64) cap[capCount++]=p;
                }
            }
            if(db<=0) clipped[count++]=quad[i];
        }
        if(facing(quad[0],quad[corners-1],quad[1])<0) return;
        for(unsigned i=1;i+1<count;++i)
            raster.triangle(vertex(clipped[0]),vertex(clipped[i]),vertex(clipped[i+1]),color,false,0,owner);
    }
    void liquidCap(Vec3 *cap,unsigned count,bool clear,unsigned owner) {
        if(count<3) return;
        Vec3 center{};for(unsigned i=0;i<count;++i) center=center+cap[i]*(1.f/count);
        std::sort(cap,cap+count,[center](Vec3 a,Vec3 b){return atan2f(a.z-center.z,a.x-center.x)<atan2f(b.z-center.z,b.x-center.x);});
        for(unsigned i=0;i<count;++i)
            raster.triangle(vertex(center),vertex(cap[i]),vertex(cap[(i+1)%count]),clear ? rgb(24,32,22) : water,false,0,owner);
        for(unsigned i=0;i<count;++i) line(cap[i],cap[(i+1)%count],clear ? contour : jade,.7f,true,owner);
    }
    void spout(Vessel id,const BodyPose &transform,float mirror,bool mask,float level,bool clear,float slosh,const Ripple &ripple) {
        constexpr unsigned columns=16;
        const auto profile=spoutShape(id);Vec3 normals[5];
        for(unsigned row=0;row<profile.count;++row) normals[row]=profile.normal(row);
        const auto at=[&](unsigned row,unsigned side,float inset) {
            const auto section=profile.sections[row];const auto c=circle()[(side%columns)*3];
            const float radius=section.radius-inset;
            return transform.at({mirror*(section.x+normals[row].x*c.x*radius),section.y+normals[row].y*c.x*radius,c.y*radius});
        };
        const auto outer=[&](unsigned row,unsigned side){return at(row,side,0);};
        if(mask) {maskMesh<columns>(profile.count,outer,surface(id));return;}
        Vec3 cap[64];unsigned count=0;
        for(unsigned row=0;row+1<profile.count;++row) for(unsigned side=0;side<columns;++side) {
            const Vec3 quad[]={at(row,side,1.6f),at(row,side+1,1.6f),at(row+1,side+1,1.6f),at(row+1,side,1.6f)};
            // Mirroring the brewing pot reverses mesh winding.
            Vec3 ordered[4];for(unsigned i=0;i<4;++i) ordered[i]=quad[mirror<0 ? 3-i : i];
            const auto c=circle()[side*3];const auto n=normals[row];
            const Vec3 normal{mirror*n.x*c.x*transform.cosine-n.y*c.x*transform.sine,
                              mirror*n.x*c.x*transform.sine+n.y*c.x*transform.cosine,c.y};
            wetFace(ordered,4,level,transform,slosh,ripple,surface(id),liquidShade(normal,clear),cap,count);
        }
        liquidCap(cap,count,clear,surface(id));
        const auto tip=profile.sections[profile.count-1];const Vec3 center=transform.at({mirror*tip.x,tip.y,0});
        for(unsigned side=0;side<columns;++side) {
            const Vec3 triangle[]={center,at(profile.count-1,side+(mirror<0 ? 1 : 0),1.6f),at(profile.count-1,side+(mirror<0 ? 0 : 1),1.6f)};
            wetFace(triangle,3,level,transform,slosh,ripple,surface(id),clear ? water : jade,nullptr,count);
        }
        wireMesh<columns>(profile.count,outer,contour,1.15f);
        for(unsigned inner=0;inner<2;++inner) for(unsigned side=0;side<columns;++side)
            line(at(profile.count-1,side,inner ? 1.6f : 0),at(profile.count-1,side+1,inner ? 1.6f : 0),inner ? dim : contour,inner ? .8f : 1.15f,true,surface(id));
    }
    void vessel(Vessel id,const BodyPose &transform,float volume,bool clear,float slosh,const Ripple &ripple,float mirror=1) {
        const Shape body=shape(id);
        const float level=volume>.000001f ? fillPlane(body,transform,volume) : -std::numeric_limits<float>::infinity();
        Section inside[13];Shape cavity=body;
        if(id!=Vessel::Strainer) {
            unsigned count=1;inside[0]={3.2f,body.radius(3.2f)-3.2f};
            for(unsigned row=0;row<body.count;++row) if(body.sections[row].y>3.2f)
                inside[count++]={body.sections[row].y,body.sections[row].radius-3.2f};
            cavity={inside,count,body.capacity};
        }
        if(volume>.000001f) liquid(cavity,transform,level,clear,slosh,ripple,surface(id));
        accessories(id,transform,mirror);
        wireMesh<sides>(body.count,[&](unsigned row,unsigned side){return meshPoint(body,transform,row,side);});
        ring(transform,0,body.sections[0].radius,dim,.8f,surface(id));
        ring(transform,body.height(),body.sections[body.count-1].radius,contour);
        if(id!=Vessel::Strainer) {
            wireMesh<sides>(cavity.count,[&](unsigned row,unsigned side){return meshPoint(cavity,transform,row,side);},dim,.75f,surface(id));
            ring(transform,cavity.sections[0].y,cavity.sections[0].radius,dim,.75f,surface(id));
            ring(transform,body.height(),cavity.sections[cavity.count-1].radius,dim,.8f,surface(id));
        }
        if(id==Vessel::Pot || id==Vessel::Kettle) spout(id,transform,mirror,false,level,clear,slosh,ripple);
        if(id==Vessel::Kettle) lid(transform,body.height()+1,31);
        if(ripple.energy>.03f && volume>.00001f && id!=Vessel::Strainer) {
            for(unsigned n=0;n<2;++n) {
                const float progress=fmodf(ripple.phase/(2*pi)+n*.5f,1.f);
                const float radius=(4+progress*20)*std::min(1.f,volume*25);
                Vec3 last{}; bool lastInside=false;
                for(unsigned i=0;i<=28;++i) {
                    const float a=i*2*pi/28;
                    const Vec3 p=transform.origin+Vec3{cosf(a)*radius,level-transform.origin.y+.3f,sinf(a)*radius};
                    const bool inside=radius<body.radius(level-transform.origin.y)-3;
                    if(i && inside && lastInside) line(last,p,water,.65f*(1-progress)+.4f);
                    last=p; lastInside=inside;
                }
            }
        }
    }
    void liquid(Shape body,const BodyPose &transform,float level,bool clear,float slosh,const Ripple &ripple,unsigned owner) {
        Vec3 cap[64]; unsigned capCount=0;
        for(unsigned row=1;row<body.count;++row) for(unsigned side=0;side<sides;++side) {
            Vec3 quad[4]={meshPoint(body,transform,row-1,side),meshPoint(body,transform,row-1,side+1),
                          meshPoint(body,transform,row,side+1),meshPoint(body,transform,row,side)};
            const auto c=circle()[(side*2+1)%48];
            const Vec3 normal{c.x*transform.cosine,c.x*transform.sine,c.y};
            wetFace(quad,4,level,transform,slosh,ripple,owner,liquidShade(normal,clear),cap,capCount);
        }
        liquidCap(cap,capCount,clear,owner);
    }
    void strainer(const State &s) {
        const auto transform=pose(Phase::Brew,0,Vessel::Strainer);
        // Reveal the basket through its glass parent, retaining other occluders.
        maskVessel(Vessel::Strainer,transform);
        path({{-52,33,-4},{44,33,-4}},transform,contour,.9f);
        path({{-52,33,1},{-27,29,1},{25,29,1},{44,33,1}},transform,contour,.9f);
        vessel(Vessel::Strainer,transform,s.sieve,true,0,{});
        for(unsigned row=0;row<4;++row) for(unsigned i=0;i<12;++i) {
            const float angle=i*2*pi/12;
            const float y=6+row*5.5f,r=shape(Vessel::Strainer).radius(y);
            const Vec3 p=transform.at({cosf(angle)*r,y,sinf(angle)*r});
            if(cosf(angle)*(-sy)+sinf(angle)*cy>0) line(p,p+Vec3{0,.65f,0},dim,.75f);
        }
        for(unsigned i=0;i<17;++i) {
            const float a=i*2.39996f,r=4+(i%5)*3.2f;
            const float lift=s.sieve>0 ? sinf(s.time*8+i)*.8f : 0;
            const Vec3 p=transform.at({cosf(a)*r,32+lift,sinf(a)*r});
            line(p,p+Vec3{2,1,-1},i%3 ? jade : dim,1.2f);
        }
    }
    static float jetWidth(const Particle &p) {
        const float speed=sqrtf(p.velocity.x*p.velocity.x+p.velocity.y*p.velocity.y+p.velocity.z*p.velocity.z);
        return std::max(.65f,p.jetWidth*sqrtf(p.emissionSpeed/std::max(1.f,speed)))*(1+.045f*sinf(p.age*35));
    }
    void stream(Vec3 from,Vec3 to,float startWidth,float endWidth,uint16_t color) {
        const auto a=vertex(from),b=vertex(to);
        const float dx=b.point.x-a.point.x,dy=b.point.y-a.point.y;
        const float length=sqrtf(dx*dx+dy*dy);
        if(length<.01f) return;
        const float nx=-dy/length*.5f,ny=dx/length*.5f;
        const ScreenVertex leftA{{a.point.x+nx*startWidth,a.point.y+ny*startWidth},a.depth};
        const ScreenVertex rightA{{a.point.x-nx*startWidth,a.point.y-ny*startWidth},a.depth};
        const ScreenVertex leftB{{b.point.x+nx*endWidth,b.point.y+ny*endWidth},b.depth};
        const ScreenVertex rightB{{b.point.x-nx*endWidth,b.point.y-ny*endWidth},b.depth};
        raster.triangle(leftA,rightA,rightB,color,false);
        raster.triangle(leftA,rightB,leftB,color,false);
        raster.line(a,b,water,.5f);
    }
    void waterParticles(const State &s) {
        std::array<const Particle*,112> jets{}; unsigned count=0;
        for(const auto &p:s.particles) if(p.active && p.kind==WaterKind::Jet) jets[count++]=&p;
        std::sort(jets.begin(),jets.begin()+count,[](const Particle *a,const Particle *b){return a->age<b->age;});
        const uint16_t color=s.phase==Phase::Brew ? water : jade;
        for(unsigned i=0;i<count;++i) {
            const auto &p=*jets[i];
            if(i==0 && s.jetOpen && p.age<.025f) {
                if(p.jetWidth>0) stream(s.spoutPosition(),p.position,p.jetWidth,jetWidth(p),color);
                else line(s.spoutPosition(),p.position,color,1.1f+s.flow*1.4f,false);
            }
            if(i && p.age-jets[i-1]->age<.04f) {
                const auto &previous=*jets[i-1];
                if(p.jetWidth>0) stream(previous.position,p.position,jetWidth(previous),jetWidth(p),color);
                else line(previous.position,p.position,color,1.1f+s.flow*1.4f,false);
            }
        }
        for(const auto &p:s.particles) if(p.active && p.kind!=WaterKind::Jet) {
            const float size=p.kind==WaterKind::Drip ? 1.6f : p.kind==WaterKind::Runoff ? 1.8f : 1.1f;
            line(p.position,p.position-p.velocity*(p.kind==WaterKind::Runoff ? .025f : .009f),p.kind==WaterKind::Drip ? water : jade,size,false);
        }
    }
    void puddle(const State &s) {
        if(s.ground<.00001f) return;
        Vec3 points[36]; const float radius=std::min(81.f,8+sqrtf(s.ground/.15f)*32);
        for(unsigned i=0;i<36;++i) {
            const float a=i*2*pi/36,r=radius*(1+.06f*sinf(a*3)+.035f*cosf(a*7));
            points[i]=s.puddleCenter+Vec3{cosf(a)*r,0,sinf(a)*r*.65f};
        }
        polygon(points,36,jade);
    }
};
inline void draw(Renderer &renderer,const State &state) { renderer.scene(state); }
} // namespace tea
