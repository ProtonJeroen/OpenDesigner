#include "CylindricalHoleRecognition.h"
#include "BRepTiming.h"
#include "BRepMeasurement.h"
#include "CylindricalMoveGeometry.h"
#include "BRepReconstruction.h"
#include "MoveFaceGeometry.h"
#include "BooleanGeometry.h"
#include <BRepAdaptor_Surface.hxx>
#include <BRepAdaptor_Curve2d.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepFeat_SplitShape.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepTools.hxx>
#include <BRep_Tool.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Solid.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <gp_Cylinder.hxx>
#include <gp_Circ.hxx>
#include <gp_Trsf.hxx>
#include <cmath>
#include <array>
#include <tuple>
#include <iostream>
#include <limits>
#include <numbers>
#include <sstream>
#include <stdexcept>

using namespace CylindricalMoveGeometry;
namespace {
constexpr double pi=std::numbers::pi;
void require(bool condition,const std::string& message) {if(!condition) throw std::runtime_error(message);}
void near(double a,double b,const char* message) {require(std::abs(a-b)<1.e-6*std::max(1.,std::abs(b)),message);}
TopoDS_Face mantle(const TopoDS_Shape& shape) {
    for(TopExp_Explorer f(shape,TopAbs_FACE);f.More();f.Next())
        if(BRepAdaptor_Surface(TopoDS::Face(f.Current())).GetType()==GeomAbs_Cylinder) return TopoDS::Face(f.Current());
    return {};
}
TopoDS_Shape block() {return BRepPrimAPI_MakeBox(100,80,30).Shape();}
TopoDS_Shape fixture() {
    return BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,-5),gp_Dir(0,0,1)),10,40).Shape());
}
std::string serialized(const TopoDS_Shape& s) {std::ostringstream out;BRepTools::Write(s,out);return out.str();}
double volume(const TopoDS_Shape& s) {GProp_GProps p;BRepGProp::VolumeProperties(s,p);return p.Mass();}
void occupancy(const TopoDS_Shape& shape,double cx,double cy,const gp_Trsf& transform=gp_Trsf()) {
    // Independent analytic membership of the box minus a disk, at points
    // away from surfaces; includes the filled old footprint and removed new one.
    for(int i=-1;i<=21;++i) for(int j=-1;j<=17;++j) for(double z:{-1.,7.,23.,31.}) {
        const double x=i*5.+.37,y=j*5.+.61;
        const double r2=(x-cx)*(x-cx)+(y-cy)*(y-cy);
        if(std::abs(r2-100)<1.e-5) continue;
        const bool in=x>0&&x<100&&y>0&&y<80&&z>0&&z<30&&r2>100;
        BRepClass3d_SolidClassifier c(shape,gp_Pnt(x,y,z).Transformed(transform),1.e-7);
        require(c.State()==(in?TopAbs_IN:TopAbs_OUT),"Analytic material occupancy mismatch");
    }
}
void certified(const TopoDS_Shape& shape,double expected) {
    double v=0;require(BRepReconstruction::validSolid(shape,v),"Result is not a certified connected solid");near(v,expected,"Wrong volume");
    TopTools_IndexedMapOfShape edges;TopExp::MapShapes(shape,TopAbs_EDGE,edges);
    for(int e=1;e<=edges.Extent();++e) {
        int uses=0;
        for(TopExp_Explorer f(shape,TopAbs_FACE);f.More();f.Next())
            for(TopExp_Explorer it(f.Current(),TopAbs_EDGE);it.More();it.Next()) if(it.Current().IsSame(edges(e))) ++uses;
        require(uses==2&&!BRep_Tool::Degenerated(TopoDS::Edge(edges(e))),"Nonmanifold edge");
    }
}
void moveCase(double dx,double dy,double expected,Code code=Code::Moved,const gp_Trsf& transform=gp_Trsf(),bool located=false) {
    auto source=fixture();
    if(located) source.Location(TopLoc_Location(transform));
    else source=BRepBuilderAPI_Transform(source,transform,true).Shape();
    const auto before=serialized(source);
    const auto result=moveThroughHole(source,mantle(source),gp_Vec(dx,dy,0).Transformed(transform));
    require(bool(result),"Move refused: "+result.message);require(result.code==code,"Unexpected success diagnostic");
    certified(result.shape,expected);occupancy(result.shape,30+dx,40+dy,transform);
    near(result.radius,10,"Changed hole radius");near(result.height,30,"Changed axial span");
    require(result.axis.Direction().IsParallel(gp_Dir(0,0,1).Transformed(transform),1.e-8),"Changed axis direction");
    const gp_Ax1 expectedAxis(gp_Pnt(30+dx,40+dy,0).Transformed(transform),gp_Dir(0,0,1).Transformed(transform));
    require(result.axis.IsCoaxial(expectedAxis,1.e-8,1.e-6),"Wrong translated axis");
    int cylinders=0;
    for(TopExp_Explorer f(result.shape,TopAbs_FACE);f.More();f.Next()) {
        const BRepAdaptor_Surface s(TopoDS::Face(f.Current()));
        if(s.GetType()==GeomAbs_Cylinder) {++cylinders;near(s.Cylinder().Radius(),10,"Wrong result cylinder radius");
            require(s.Cylinder().Axis().IsCoaxial(expectedAxis,1.e-8,1.e-6),"Wrong result cylinder axis");}
    }
    require(code==Code::HoleExited?cylinders==0:cylinders>0,"Incorrect cylindrical target survival");
    require(serialized(source)==before,"Source B-Rep mutated");
}
TopoDS_Shape splitMantle(bool axial) {
    const auto source=fixture();
    const auto face=mantle(source);
    // Split with a circular section or a generator opposite the existing seam.
    // Recognition must handle both adjacent bands and angular patches, ignoring
    // internal edges while assembling the two exterior rims.
    BRepFeat_SplitShape split(source);
    if(axial) split.Add(BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(gp_Pnt(30,40,15),gp_Dir(0,0,1)),10)).Edge(),face);
    else split.Add(BRepBuilderAPI_MakeEdge(gp_Pnt(20,40,0),gp_Pnt(20,40,30)).Edge(),face);
    split.Build();require(split.IsDone(),"Could not create split mantle fixture");
    return split.Shape();
}
void splitMantleCase(bool axial) {
    const auto shape=splitMantle(axial);const auto before=serialized(shape);
    int cylinders=0;
    for(TopExp_Explorer f(shape,TopAbs_FACE);f.More();f.Next())
        if(BRepAdaptor_Surface(TopoDS::Face(f.Current())).GetType()==GeomAbs_Cylinder) ++cylinders;
    require(cylinders==2,"Fixture did not split mantle");
    const auto result=moveThroughHole(shape,mantle(shape),gp_Vec(25,5,0));
    require(bool(result),"Split mantle refused: "+result.message);
    certified(result.shape,240000-3000*pi);occupancy(result.shape,55,45);
    require(serialized(shape)==before,"Split mantle source mutated");
}
void refused(const TopoDS_Shape& source,const TopoDS_Face& face,const gp_Vec& delta,Status status) {
    const auto before=serialized(source);const auto result=moveThroughHole(source,face,delta);
    require(!result&&result.shape.IsNull(),"Refusal returned geometry");
    require(result.status==status,"Wrong refusal category: "+result.message);
    require(!result.message.empty(),"Missing refusal diagnostic");require(serialized(source)==before,"Refusal mutated source");
}
TopoDS_Shape bossFixture() {
    return BooleanGeometry::combine<BRepAlgoAPI_Fuse>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,30),gp_Dir(0,0,1)),10,20).Shape());
}
void bossOccupancy(const TopoDS_Shape& shape,double cx,double cy,BossBoundaryMode policy,
                   const gp_Trsf& transform=gp_Trsf()) {
    for(int i=-3;i<=25;++i) for(int j=-3;j<=21;++j) for(double z:{-1.,7.,29.,31.,43.,49.,51.}) {
        const double x=i*5.+.37,y=j*5.+.61;
        const double r2=(x-cx)*(x-cx)+(y-cy)*(y-cy);
        if(std::abs(r2-100)<1.e-5) continue;
        const bool inFootprint=x>0&&x<100&&y>0&&y<80;
        const bool inStock=inFootprint&&z>0&&z<30;
        const bool inBoss=r2<100&&z>30&&z<50&&(policy==BossBoundaryMode::Extend||inFootprint);
        BRepClass3d_SolidClassifier c(shape,gp_Pnt(x,y,z).Transformed(transform),1.e-7);
        require(c.State()==(inStock||inBoss?TopAbs_IN:TopAbs_OUT),"Boss analytic material occupancy mismatch");
    }
}
TopoDS_Shape bossCase(double dx,double dy,BossBoundaryMode policy,double expected,
                      const gp_Trsf& transform=gp_Trsf(),bool located=false) {
    auto source=bossFixture();
    if(located) source.Location(TopLoc_Location(transform));
    else source=BRepBuilderAPI_Transform(source,transform,true).Shape();
    const auto before=serialized(source);
    const auto result=moveBoss(source,mantle(source),gp_Vec(dx,dy,0).Transformed(transform),policy);
    require(bool(result),"Boss move refused: "+result.message);
    require(result.code==(dx==0&&dy==0?Code::Unchanged:Code::Moved),"Unexpected boss success code");
    require(result.message.find(policy==BossBoundaryMode::Trim?"Trim":"Extend")!=std::string::npos,"Missing explicit policy diagnostic");
    certified(result.shape,expected);bossOccupancy(result.shape,30+dx,40+dy,policy,transform);
    near(result.radius,10,"Changed boss radius");near(result.height,20,"Changed boss height");
    const gp_Ax1 axis(gp_Pnt(30+dx,40+dy,30).Transformed(transform),gp_Dir(0,0,1).Transformed(transform));
    require(result.axis.IsCoaxial(axis,1.e-8,1.e-6),"Wrong translated boss axis");
    double mantleArea=0,capArea=0;
    for(TopExp_Explorer it(result.shape,TopAbs_FACE);it.More();it.Next()) {
        const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
        GProp_GProps p;BRepGProp::SurfaceProperties(f,p);
        if(s.GetType()==GeomAbs_Cylinder) {
            near(s.Cylinder().Radius(),10,"Wrong final boss radius");
            require(s.Cylinder().Axis().IsCoaxial(axis,1.e-8,1.e-6),"Wrong final boss cylinder");
            mantleArea+=p.Mass();
        } else if(s.GetType()==GeomAbs_Plane&&s.Plane().Axis().Direction().IsParallel(axis.Direction(),1.e-8)&&
                  s.Plane().Distance(gp_Pnt(30+dx,40+dy,50).Transformed(transform))<1.e-6)
            capArea+=p.Mass();
    }
    require(mantleArea>0,"Lost boss curved wall");
    if(policy==BossBoundaryMode::Extend) {near(mantleArea,400*pi,"Extend truncated the mantle");near(capArea,100*pi,"Extend truncated the cap");}
    require(serialized(source)==before,"Boss source mutated");return result.shape;
}
void bossRefused(const TopoDS_Shape& source,const TopoDS_Face& face,const gp_Vec& delta,
                 BossBoundaryMode policy,Status status,Code code) {
    const auto before=serialized(source);const auto result=moveBoss(source,face,delta,policy);
    require(!result&&result.shape.IsNull(),"Boss refusal returned geometry");
    require(result.status==status&&result.code==code,"Wrong boss diagnostic: "+result.message);
    require(!result.message.empty(),"Missing boss error");require(serialized(source)==before,"Boss refusal mutated input");
}
void bossTests() {
    const double full=240000+2000*pi,half=240000+1000*pi,quarter=240000+500*pi;
    const double segment=100*std::acos(.5)-5*std::sqrt(75.);
    for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        bossCase(0,0,policy,full);
        bossCase(70,0,policy,policy==BossBoundaryMode::Trim?half:full);
        bossCase(-30,0,policy,policy==BossBoundaryMode::Trim?half:full);
        bossCase(75,0,policy,policy==BossBoundaryMode::Trim?240000+20*segment:full);
        bossCase(70,40,policy,policy==BossBoundaryMode::Trim?quarter:full);
        bossCase(-22,-32,policy,policy==BossBoundaryMode::Trim?full-20*(200*std::acos(.8)-16*6):full);
        // Last case crosses two sides near a corner; the discarded segments do
        // not overlap because the corner lies outside the circle.
        gp_Trsf transform;transform.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(1,2,3)),.71);
        transform.SetTranslationPart(gp_Vec(210,-130,73));
        bossCase(70,0,policy,policy==BossBoundaryMode::Trim?half:full,transform);
        bossCase(75,0,policy,policy==BossBoundaryMode::Trim?240000+20*segment:full,transform,true);
        const auto source=bossFixture();const auto face=mantle(source);
        for(double dx:{80.,100.}) // tangent line contact and full separation
            bossRefused(source,face,gp_Vec(dx,0,0),policy,Status::Failure,Code::DisconnectedBoss);
        bossRefused(source,face,gp_Vec(3,0,1),policy,Status::InvalidInput,Code::InvalidDisplacement);
        bossRefused(source,face,gp_Vec(std::numeric_limits<double>::quiet_NaN(),0,0),policy,Status::InvalidInput,Code::InvalidDisplacement);
        bossRefused(source,{},gp_Vec(3,0,0),policy,Status::Unsupported,Code::UnsupportedFeature);
        const auto standalone=BRepPrimAPI_MakeCylinder(10,20).Shape();
        bossRefused(standalone,mantle(standalone),gp_Vec(3,0,0),policy,Status::Unsupported,Code::UnsupportedFeature);
        const auto hole=fixture();
        bossRefused(hole,mantle(hole),gp_Vec(3,0,0),policy,Status::Unsupported,Code::UnsupportedFeature);
        // Phase 9D.7B recognizes this current overhanging boss independently
        // of its creation. Both policies must now reconstruct certified material.
        const auto partial=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,40,30),gp_Dir(0,0,1)),10,20).Shape());
        const auto partialBefore=serialized(partial);
        const auto movedPartial=moveBoss(partial,mantle(partial),gp_Vec(3,0,0),policy);
        require(bool(movedPartial),"Boundary boss move refused: "+movedPartial.message);
        auto feature=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(3,40,30),gp_Dir(0,0,1)),10,20).Shape();
        if(policy==BossBoundaryMode::Trim) feature=BooleanGeometry::combine<BRepAlgoAPI_Common>(
            feature,BRepPrimAPI_MakeBox(100,80,50).Shape());
        const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(block(),feature);
        require(BRepReconstruction::equivalent(movedPartial.shape,expected),"Boundary boss policy changed expected material");
        const double footprint=100*(pi/2+std::asin(.3))+3*std::sqrt(91.);
        certified(movedPartial.shape,policy==BossBoundaryMode::Trim?240000+20*footprint:full);
        bossOccupancy(movedPartial.shape,3,40,policy);
        require(serialized(partial)==partialBefore,"Boundary boss move mutated input");
        const auto two=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(source,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(70,40,30),gp_Dir(0,0,1)),5,20).Shape());
        const auto movedTwo=moveBoss(two,mantle(two),gp_Vec(3,0,0),policy);
        require(bool(movedTwo),"Independent second boss was refused: "+movedTwo.message);certified(movedTwo.shape,240000+2500*pi);
    }
    const auto trim=bossCase(25,5,BossBoundaryMode::Trim,full);
    const auto extend=bossCase(25,5,BossBoundaryMode::Extend,full);
    require(BRepReconstruction::equivalent(trim,extend),"Interior boss policies differ");
    const auto source=bossFixture();
    bossRefused(source,mantle(source),gp_Vec(1,0,0),static_cast<BossBoundaryMode>(99),Status::InvalidInput,Code::InvalidPolicy);
    // Surface parameterization may point from the cap toward the support.
    // Recognition must infer the attachment side, without reversing the axis.
    const auto reversed=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,50),gp_Dir(0,0,-1)),10,20).Shape());
    const auto reversedBefore=serialized(reversed);
    for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        const auto result=moveBoss(reversed,mantle(reversed),gp_Vec(70,0,0),policy);
        require(bool(result),"Reversed-axis boss refused: "+result.message);
        require(result.axis.Direction().IsEqual(BRepAdaptor_Surface(mantle(reversed)).Cylinder().Axis().Direction(),1.e-8),"Boss axis was reversed");
        certified(result.shape,policy==BossBoundaryMode::Trim?half:full);bossOccupancy(result.shape,100,40,policy);
        require(serialized(reversed)==reversedBefore,"Reversed-axis source mutated");
    }
    for(bool axial:{true,false}) {
        BRepFeat_SplitShape split(source);
        if(axial) split.Add(BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(gp_Pnt(30,40,40),gp_Dir(0,0,1)),10)).Edge(),mantle(source));
        else split.Add(BRepBuilderAPI_MakeEdge(gp_Pnt(20,40,30),gp_Pnt(20,40,50)).Edge(),mantle(source));
        split.Build();require(split.IsDone(),"Boss split fixture failed");
        const auto shape=split.Shape();const auto before=serialized(shape);
        for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
            const auto result=moveBoss(shape,mantle(shape),gp_Vec(70,0,0),policy);
            require(bool(result),"Split boss refused: "+result.message);
            certified(result.shape,policy==BossBoundaryMode::Trim?half:full);bossOccupancy(result.shape,100,40,policy);
            require(serialized(shape)==before,"Split boss source mutated");
        }
    }
}
void independentFeatureTests() {
    const auto stock=BRepPrimAPI_MakeBox(163,80,60).Shape();
    struct Feature {double x,r,height;bool boss;};
    const auto cylinder=[](const Feature& f) {
        return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(f.x,36,f.boss?60:0),gp_Dir(0,0,1)),f.r,f.height).Shape();
    };
    const auto apply=[&](const TopoDS_Shape& shape,const Feature& f) {
        return f.boss?BooleanGeometry::combine<BRepAlgoAPI_Fuse>(shape,cylinder(f)):BooleanGeometry::combine<BRepAlgoAPI_Cut>(shape,cylinder(f));
    };
    const auto selected=[](const TopoDS_Shape& shape,double radius) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto face=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(face);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return face;
        }
        return TopoDS_Face();
    };
    for(const auto kinds:{std::pair{false,true},std::pair{false,false},std::pair{true,true}}) {
        const std::array<Feature,2> features{{{54,17,kinds.first?25.:60.,kinds.first},{121,18,kinds.second?55.:60.,kinds.second}}};
        const auto source=apply(apply(stock,features[0]),features[1]);const auto before=serialized(source);
        for(int which=0;which<2;++which) {
            const auto& f=features[which];const auto face=selected(source,f.r);
            for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
                if(!f.boss&&policy==BossBoundaryMode::Trim) continue;
                // Includes both directions, hole exit and boss edge crossings.
                for(double dx:{which==0?-8.:8.,which==0?-54.:42.}) {
                    const auto moved=f.boss?moveBoss(source,face,gp_Vec(dx,0,0),policy):moveThroughHole(source,face,gp_Vec(dx,0,0));
                    require(bool(moved),"Independent feature move refused: "+moved.message);
                    auto translated=f;translated.x+=dx;
                    auto material=cylinder(translated);
                    if(f.boss&&policy==BossBoundaryMode::Trim) {
                        const auto sides=BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,f.height).Shape();
                        material=BooleanGeometry::combine<BRepAlgoAPI_Common>(material,sides);
                    }
                    auto expected=apply(stock,features[1-which]);
                    expected=f.boss?BooleanGeometry::combine<BRepAlgoAPI_Fuse>(expected,material):BooleanGeometry::combine<BRepAlgoAPI_Cut>(expected,material);
                    require(BRepReconstruction::equivalent(moved.shape,expected),"Unselected feature changed material");
                    certified(moved.shape,volume(expected));
                    for(int x=-7;x<=176;x+=7) for(int y=-3;y<=85;y+=8) for(double z:{-1.,10.,59.,61.,70.,114.,116.}) {
                        const double px=x+.31,py=y+.47;bool inside=px>0&&px<163&&py>0&&py<80&&z>0&&z<60;
                        for(int i=0;i<2;++i) {
                            const auto item=i==which?translated:features[i];
                            const bool circle=(px-item.x)*(px-item.x)+(py-36)*(py-36)<item.r*item.r;
                            if(item.boss) inside=inside||(circle&&z>60&&z<60+item.height&&
                                (i!=which||policy==BossBoundaryMode::Extend||(px>0&&px<163&&py>0&&py<80)));
                            else if(circle&&z>0&&z<60) inside=false;
                        }
                        BRepClass3d_SolidClassifier classifier(moved.shape,gp_Pnt(px,py,z),1.e-7);
                        require(classifier.State()==(inside?TopAbs_IN:TopAbs_OUT),"Independent analytic occupancy mismatch");
                    }
                    const auto remaining=selected(moved.shape,features[1-which].r);
                    require(!remaining.IsNull(),"Lost unselected cylindrical mantle");
                    const auto old=selected(source,features[1-which].r);
                    GProp_GProps a,b;BRepGProp::SurfaceProperties(old,a);BRepGProp::SurfaceProperties(remaining,b);
                    near(a.Mass(),b.Mass(),"Unselected mantle area changed");
                    require(serialized(source)==before,"Independent source mutated");
                }
                const double collision=features[1-which].x-f.x;
                const auto failed=f.boss?moveBoss(source,face,gp_Vec(collision,0,0),policy):moveThroughHole(source,face,gp_Vec(collision,0,0));
                require(!failed&&failed.shape.IsNull()&&failed.code==Code::InteractingFeatures,"Interacting features were accepted");
                require(serialized(source)==before,"Interacting failure mutated source");
            }
        }
        // Entire exit removes only the selected hole, leaving the other feature.
        if(!features[0].boss) {
            const auto exited=moveThroughHole(source,selected(source,17),gp_Vec(-110,0,0));
            require(bool(exited)&&exited.code==Code::HoleExited,"Multi-feature hole exit failed");
            require(BRepReconstruction::equivalent(exited.shape,apply(stock,features[1])),"Hole exit lost unrelated feature");
        }
        if(!features[0].boss&&features[1].boss) {
            gp_Trsf transform;transform.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.71);
            transform.SetTranslationPart(gp_Vec(210,-130,73));
            const auto located=source.Moved(TopLoc_Location(transform));const auto locatedBefore=serialized(located);
            const auto moved=moveThroughHole(located,selected(located,17),gp_Vec(-8,0,0).Transformed(transform));
            require(bool(moved),"Located independent features refused: "+moved.message);
            auto f=features[0];f.x-=8;const auto expected=apply(apply(stock,f),features[1]).Moved(TopLoc_Location(transform));
            require(BRepReconstruction::equivalent(moved.shape,expected)&&serialized(located)==locatedBefore,"Located independent geometry changed incorrectly");
            BRepFeat_SplitShape split(source);
            split.Add(BRepBuilderAPI_MakeEdge(gp_Circ(gp_Ax2(gp_Pnt(54,36,30),gp_Dir(0,0,1)),17)).Edge(),selected(source,17));
            split.Build();require(split.IsDone(),"Multi-feature split fixture failed");
            const auto divided=split.Shape();const auto dividedBefore=serialized(divided);
            const auto splitMove=moveThroughHole(divided,selected(divided,17),gp_Vec(-8,0,0));
            require(bool(splitMove),"Connected split mantle not recognized independently: "+splitMove.message);
            require(BRepReconstruction::equivalent(splitMove.shape,apply(apply(stock,f),features[1]))&&serialized(divided)==dividedBefore,
                "Split independent feature moved incorrectly");
        }
    }
    // A valid solid with intersecting holes is not an independent-feature input.
    const Feature a{54,17,60,false},b{70,18,60,false};
    const auto interacting=apply(apply(stock,a),b);const auto before=serialized(interacting);
    const auto refusedMove=moveThroughHole(interacting,selected(interacting,17),gp_Vec(-8,0,0));
    require(!refusedMove&&refusedMove.shape.IsNull()&&serialized(interacting)==before,"Interacting source geometry was accepted or mutated");
}
void boundaryFollowUpTests() {
    const auto forward=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(10,20,0),gp_Dir(0,0,1)),7,15).Shape();
    const auto reversed=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(10,20,15),gp_Dir(0,0,-1)),7,15).Shape();
    const auto wrongRadius=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(10,20,0),gp_Dir(0,0,1)),8,15).Shape();
    const auto wrongAxis=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(11,20,0),gp_Dir(0,0,1)),7,15).Shape();
    require(BRepReconstruction::sameAnalyticSupport(mantle(forward),mantle(reversed)),"Cylinder parameter-axis reversal changed support identity");
    require(!BRepReconstruction::sameAnalyticSupport(mantle(forward),mantle(wrongRadius))&&
            !BRepReconstruction::sameAnalyticSupport(mantle(forward),mantle(wrongAxis)),"Different cylindrical geometry matched as a support");
    const auto stock=BRepPrimAPI_MakeBox(gp_Pnt(-8,0,0),171,80,60).Shape();
    const auto bore=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,48,0),gp_Dir(0,0,1)),17,60).Shape();
    const auto boss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(98,36,60),gp_Dir(0,0,1)),18,55).Shape();
    const auto source=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore),boss);
    const auto findRadius=[](const TopoDS_Shape& shape,double radius) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return f;
        }
        return TopoDS_Face();
    };
    for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        const auto crossed=moveBoss(source,findRadius(source,18),gp_Vec(0,-29,0),policy);
        require(bool(crossed),"Boundary source setup failed: "+crossed.message);
        const auto before=serialized(crossed.shape);const auto hole=findRadius(crossed.shape,17);
        auto exterior=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(98,7,60),gp_Dir(0,0,1)),18,55).Shape();
        if(policy==BossBoundaryMode::Trim) exterior=BooleanGeometry::combine<BRepAlgoAPI_Common>(exterior,
            BRepPrimAPI_MakeBox(gp_Pnt(-8,0,60),171,80,55).Shape());
        for(double dx:{3.,-54.,-130.}) {
            const auto moved=moveThroughHole(crossed.shape,hole,gp_Vec(dx,0,0));
            require(bool(moved),"Hole poisoned by exterior boss: "+moved.message);
            const auto tool=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54+dx,48,0),gp_Dir(0,0,1)),17,60).Shape();
            const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,tool),exterior);
            require(BRepReconstruction::equivalent(moved.shape,expected),"Hole edit changed exterior boss material");certified(moved.shape,volume(expected));
            for(int x=-15;x<180;x+=9) for(int y=-20;y<90;y+=9) for(double z:{-1.,15.,59.,61.,90.,114.,116.}) {
                const double px=x+.23,py=y+.31;
                const bool body=px>-8&&px<163&&py>0&&py<80&&z>0&&z<60&&
                    (px-54-dx)*(px-54-dx)+(py-48)*(py-48)>17*17;
                const bool cap=(px-98)*(px-98)+(py-7)*(py-7)<18*18&&z>60&&z<115&&
                    (policy==BossBoundaryMode::Extend||py>0);
                BRepClass3d_SolidClassifier c(moved.shape,gp_Pnt(px,py,z),1.e-7);
                require(c.State()==(body||cap?TopAbs_IN:TopAbs_OUT),"Boundary follow-up occupancy mismatch");
            }
            require(serialized(crossed.shape)==before,"Follow-up hole operation mutated source");
        }
        const auto collision=moveThroughHole(crossed.shape,hole,gp_Vec(44,-41,0));
        require(!collision&&collision.shape.IsNull()&&collision.code==Code::InteractingFeatures,"Hole/exterior collision was accepted");
        TopoDS_Face plane;
        for(TopExp_Explorer it(crossed.shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Plane&&std::abs(s.Plane().Axis().Direction().X())>.99&&s.Plane().Distance(gp_Pnt(163,0,0))<1.e-6) {plane=f;break;}
        }
        for(double distance:{2.,-2.}) {
            QString error;const auto moved=MoveFaceGeometry::move(crossed.shape,plane,distance,error);
            require(!moved.IsNull(),"Boundary result poisoned ordinary planar Move Face: "+error.toStdString());
            const auto changedStock=BRepPrimAPI_MakeBox(gp_Pnt(-8,0,0),171+distance,80,60).Shape();
            const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(changedStock,bore),exterior);
            require(BRepReconstruction::equivalent(moved,expected),"Planar follow-up changed exterior material");certified(moved,volume(expected));
        }
        // Axial faces were recognized but could not reconstruct after either
        // boundary policy. Independent box/cylinder oracles verify actual
        // material, rather than accepting the local algorithm's own sweep.
        for(int which=0;which<3;++which) for(double distance:{2.,-2.}) {
            TopoDS_Face axial;
            const double z=which==0?0:which==1?60:115;
            for(TopExp_Explorer it(crossed.shape,TopAbs_FACE);it.More();it.Next()) {
                const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
                if(s.GetType()!=GeomAbs_Plane||!s.Plane().Axis().Direction().IsParallel(gp_Dir(0,0,1),1.e-8)||std::abs(s.Plane().Location().Z()-z)>1.e-7) continue;
                gp_Pnt center;gp_Dir n;QString error;require(MoveFaceGeometry::reference(crossed.shape,f,center,n,error),"Axial reference failed");
                if(which!=1||n.Z()>0) {axial=f;break;}
            }
            require(!axial.IsNull(),"Missing axial follow-up target");
            const double bottom=which==0?-distance:0,top=which==1?60+distance:60,cap=which==2?115+distance:115;
            const auto newStock=BRepPrimAPI_MakeBox(gp_Pnt(-8,0,bottom),171,80,top-bottom).Shape();
            const auto newBore=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,48,bottom),gp_Dir(0,0,1)),17,top-bottom).Shape();
            auto newBoss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(98,7,60),gp_Dir(0,0,1)),18,cap-60).Shape();
            if(policy==BossBoundaryMode::Trim) newBoss=BooleanGeometry::combine<BRepAlgoAPI_Common>(newBoss,
                BRepPrimAPI_MakeBox(gp_Pnt(-8,0,60),171,80,cap-60).Shape());
            auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(newStock,newBore),newBoss);
            // Lowering the support exposes the boss cylinder down to the new
            // support only over the original attached footprint.
            if(which==1&&distance<0) {
                auto extension=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(98,7,top),gp_Dir(0,0,1)),18,-distance).Shape();
                extension=BooleanGeometry::combine<BRepAlgoAPI_Common>(extension,BRepPrimAPI_MakeBox(gp_Pnt(-8,0,top),171,80,-distance).Shape());
                expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(expected,extension);
            }
            QString error;const auto moved=MoveFaceGeometry::move(crossed.shape,axial,distance,error);
            require(!moved.IsNull(),"Axial follow-up failed (policy "+std::to_string(int(policy))+", face "+std::to_string(which)+", offset "+std::to_string(distance)+"): "+error.toStdString());
            require(BRepReconstruction::equivalent(moved,expected),"Axial follow-up differs from independent material oracle");certified(moved,volume(expected));
            const auto nextHole=moveThroughHole(moved,findRadius(moved,17),gp_Vec(2,0,0));
            require(bool(nextHole),"Planar reconstruction disabled unchanged hole (policy "+std::to_string(int(policy))+", face "+std::to_string(which)+", offset "+std::to_string(distance)+"): "+nextHole.message);
            const auto shiftedBore=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(56,48,bottom),gp_Dir(0,0,1)),17,top-bottom).Shape();
            const auto holeOracle=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(expected,newBore),shiftedBore);
            require(BRepReconstruction::equivalent(nextHole.shape,holeOracle),"Subsequent hole move changed boss/planar material");
            if(which==0&&distance==2) {
                gp_Trsf rotated;rotated.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.47);rotated.SetTranslationPart(gp_Vec(201,-75,42));
                const auto placed=BRepBuilderAPI_Transform(crossed.shape,rotated,true).Shape();
                const auto placedTarget=TopoDS::Face(BRepBuilderAPI_Transform(axial,rotated,true).Shape());
                // Resolve actual membership geometrically, never pass the
                // separately transformed face as though it were a subshape.
                TopoDS_Face member;
                for(TopExp_Explorer it(placed,TopAbs_FACE);it.More();it.Next())
                    if(BRepReconstruction::sameAnalyticSupport(placedTarget,TopoDS::Face(it.Current()))) {member=TopoDS::Face(it.Current());break;}
                BRepReconstruction::Result local;
                require(BRepReconstruction::movePlanarLocal(placed,member,distance,local,error),"Rotated local planar move failed: "+error.toStdString());
                require(BRepReconstruction::equivalent(local.solid,BRepBuilderAPI_Transform(expected,rotated,true).Shape()),"Rotated local material changed");
                require(!BRepReconstruction::movePlanarLocal(crossed.shape,axial,-100,local,error)&&local.solid.IsNull(),"Sweep through opposite material boundary accepted");
            }
            if(which==1&&distance==2) {
                BRepReconstruction::Result local;
                require(!BRepReconstruction::movePlanarLocal(crossed.shape,axial,100,local,error)&&local.solid.IsNull(),"Sweep past boss cap invented a reversed cylindrical cavity");
            }
            for(const auto p:{gp_Pnt(10,10,-1),gp_Pnt(10,10,61),gp_Pnt(98,-5,80),gp_Pnt(54,48,20),gp_Pnt(98,7,116)}) {
                BRepClass3d_SolidClassifier actual(moved,p,1.e-7),oracle(expected,p,1.e-7);
                require(actual.State()==oracle.State(),"Axial follow-up occupancy mismatch");
            }
        }
        BRepReconstruction::Result rejected;QString reason;
        // Trim's merged front cut plane meets a curved wall across its movement
        // direction. Extend's stock front is still an invariant rectangular patch.
        for(TopExp_Explorer it(crossed.shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Plane&&s.Plane().Axis().Direction().IsParallel(gp_Dir(0,1,0),1.e-8)&&s.Plane().Distance(gp_Pnt())<1.e-7) {
                const bool accepted=BRepReconstruction::movePlanarLocal(crossed.shape,f,2,rejected,reason);
                if(policy==BossBoundaryMode::Trim)
                    require(!accepted&&rejected.solid.IsNull()&&!reason.isEmpty(),"Unsupported transverse intersection accepted");
                else {
                    const auto expanded=BRepPrimAPI_MakeBox(gp_Pnt(-8,-2,0),171,82,60).Shape();
                    const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(expanded,bore),exterior);
                    require(accepted&&BRepReconstruction::equivalent(rejected.solid,expected),"Extend front plane failed independent material check");
                }
            }
        }
        const auto secondBoss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(20,20,60),gp_Dir(0,0,1)),6,15).Shape();
        const auto multiple=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(crossed.shape,secondBoss);
        const auto multipleStamp=serialized(multiple);
        const auto independent=moveBoss(multiple,findRadius(multiple,6),gp_Vec(5,0,0),policy);
        require(bool(independent),"Boundary boss disabled an independent boss: "+independent.message);
        const auto expectedMultiple=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(crossed.shape,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(25,20,60),gp_Dir(0,0,1)),6,15).Shape());
        require(BRepReconstruction::equivalent(independent.shape,expectedMultiple),"Independent boss move changed boundary feature");
        certified(independent.shape,volume(expectedMultiple));require(serialized(multiple)==multipleStamp,"Independent boss move mutated its source");
        require(serialized(crossed.shape)==before,"Boundary follow-up mutated original geometry");
    }
}
void localNeighborhoodTests() {
    const auto stock=BRepPrimAPI_MakeBox(163,80,60).Shape();
    const auto hole=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,0),gp_Dir(0,0,1)),17,60).Shape();
    const auto boss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(121,36,60),gp_Dir(0,0,1)),18,55).Shape();
    const auto find=[](const TopoDS_Shape& shape,double radius) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return f;
        }return TopoDS_Face();
    };
    const auto original=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,hole),boss);
    const auto opened=moveThroughHole(original,find(original,17),gp_Vec(-54,0,0));
    require(bool(opened),"Cannot open boundary hole for local test");
    const auto notch=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,36,0),gp_Dir(0,0,1)),17,60).Shape();
    const auto base=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,notch);
    for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        auto source=opened.shape;double x=121,y=36;
        for(const auto delta:{gp_Vec(-5,4,0),gp_Vec(-3,0,0)}) {
            const auto before=serialized(source);const auto target=find(source,18);
            BRepReconstruction::Neighborhood n;QString error;
            require(BRepReconstruction::neighborhood(source,target,n,error),"Neighborhood analysis failed: "+error.toStdString());
            require(!n.patch.empty()&&n.neighbors.size()==2&&!n.boundary.empty()&&BRepReconstruction::equivalent(source,n.solid),"Incorrect local topology/copy certificate");
            const auto moved=moveBoss(source,target,delta,policy);
            require(bool(moved),"Local boss after open notch failed: "+moved.message);x+=delta.X();y+=delta.Y();
            const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(base,
                BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,y,60),gp_Dir(0,0,1)),18,55).Shape());
            require(BRepReconstruction::equivalent(moved.shape,expected),"Local edit changed unrelated planar/cylindrical material");certified(moved.shape,volume(expected));
            near(moved.axis.Location().Z(),60,"Local axis anchor is not the actual rim");
            for(int i=-5;i<175;i+=7) for(int j=-4;j<86;j+=7) for(double z:{-1.,15.,59.,61.,90.,114.,116.}) {
                const double px=i+.27,py=j+.39;
                const bool body=px>0&&px<163&&py>0&&py<80&&z>0&&z<60&&(px*px+(py-36)*(py-36)>17*17);
                const bool feature=(px-x)*(px-x)+(py-y)*(py-y)<18*18&&z>60&&z<115;
                BRepClass3d_SolidClassifier c(moved.shape,gp_Pnt(px,py,z),1.e-7);
                require(c.State()==(body||feature?TopAbs_IN:TopAbs_OUT),"Local neighborhood analytic occupancy mismatch");
            }
            require(serialized(source)==before,"Local edit mutated source");source=moved.shape;
        }
        const auto before=serialized(source);
        const auto bad=moveBoss(source,find(source,18),gp_Vec(-x,36-y,0),policy);
        require(!bad&&bad.shape.IsNull()&&serialized(source)==before,"Local interaction was accepted or changed input");
    }
    // Generic acceptance: even a valid candidate must not alter material outside
    // the caller's certified region, and correspondence must name result faces.
    BRepReconstruction::Neighborhood n;QString error;BRepReconstruction::Result finished;
    require(BRepReconstruction::neighborhood(opened.shape,find(opened.shape,18),n,error),"Cannot inspect local mapping");
    auto affected=n.patch;affected.insert(affected.end(),n.neighbors.begin(),n.neighbors.end());gp_Trsf identity;
    const BRepReconstruction::LocalEdit identityEdit{
        .candidate = n.solid, .editRegion = boss, .affected = affected, .moved = {}, .displacement = identity};
    require(BRepReconstruction::finishLocal(n, identityEdit, finished, error),
            "Identity local certification failed: " + error.toStdString());
    TopTools_IndexedMapOfShape resultFaces;TopExp::MapShapes(finished.solid,TopAbs_FACE,resultFaces);
    for(const auto& mapping:finished.history) for(const auto& face:mapping.modified) require(resultFaces.Contains(face),"Local mapping names obsolete topology");
    const auto wrong=BooleanGeometry::combine<BRepAlgoAPI_Cut>(n.solid,BRepPrimAPI_MakeBox(gp_Pnt(150,65,0),20,20,20).Shape());
    const BRepReconstruction::LocalEdit outsideEdit{
        .candidate = wrong, .editRegion = boss, .affected = affected, .moved = {}, .displacement = identity};
    require(!BRepReconstruction::finishLocal(n, outsideEdit, finished, error) && finished.solid.IsNull(),
            "Outside material change passed local acceptance");
    BRep_Builder builder;TopoDS_Compound loose;builder.MakeCompound(loose);builder.Add(loose,boss);builder.Add(loose,n.neighbors.back());
    const BRepReconstruction::LocalEdit looseEdit{
        .candidate = n.solid, .editRegion = loose, .affected = affected, .moved = {}, .displacement = identity};
    require(!BRepReconstruction::finishLocal(n, looseEdit, finished, error) && finished.solid.IsNull(),
            "Local edit region with loose topology was accepted");
    // Global cylinder counts are not a local capability rule.
    auto many=BRepPrimAPI_MakeBox(320,160,40).Shape();
    for(int i=0;i<9;++i) many=BooleanGeometry::combine<BRepAlgoAPI_Cut>(many,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(20+35*(i%5),25+35*(i/5),0),gp_Dir(0,0,1)),4,40).Shape());
    many=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(many,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(285,120,40),gp_Dir(0,0,1)),8,20).Shape());
    const auto moved=moveBoss(many,find(many,8),gp_Vec(-5,-5,0),BossBoundaryMode::Extend);
    require(bool(moved),"Unrelated cylinder count disabled local capability: "+moved.message);certified(moved.shape,volume(many));
}
void openNotchTests() {
    const auto find=[](const TopoDS_Shape& shape,double radius) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto face=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(face);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return face;
        }return TopoDS_Face();
    };
    for(int variant=0;variant<3;++variant) {
        auto stock=BRepPrimAPI_MakeBox(163,80,60).Shape();
        if(variant==2) stock=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,BRepPrimAPI_MakeBox(gp_Pnt(140,65,0),23,15,60).Shape());
        stock=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(90,65,0),gp_Dir(0,0,1)),7,60).Shape());
        const double bossX=variant==0?121:variant==1?158:166;
        const auto feature=[&](double x,double height) {
            auto shape=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,36,60),gp_Dir(0,0,1)),18,height).Shape();
            if(variant==1) shape=BooleanGeometry::combine<BRepAlgoAPI_Common>(shape,BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,height).Shape());
            return shape;
        };
        const auto body=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,feature(bossX,55));
        const auto oracle=[&](double x,double y) {
            return BooleanGeometry::combine<BRepAlgoAPI_Cut>(body,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,y,0),gp_Dir(0,0,1)),17,60).Shape());
        };
        gp_Trsf placement;if(variant==2) {placement.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.57);placement.SetTranslationPart(gp_Vec(200,-80,43));}
        auto source=BRepBuilderAPI_Transform(oracle(54,36),placement,true).Shape();double x=54,y=36;
        TopoDS_Shape open;
        for(const auto delta:{gp_Vec(-54,0,0),gp_Vec(-5,0,0),gp_Vec(0,7,0),gp_Vec(33,0,0),gp_Vec(-28,0,0),gp_Vec(0,-8,0),gp_Vec(6,0,0),gp_Vec(-12,0,0),gp_Vec(30,0,0),gp_Vec(26,45,0),gp_Vec(0,5,0),gp_Vec(5,0,0),gp_Vec(0,-30,0)}) {
            const auto stamp=serialized(source);
            if((x==0&&y==36)||(x==50&&y==80)) {
                const auto reference=moveThroughHole(source,find(source,17),gp_Vec());
                require(bool(reference)&&reference.code==Code::Unchanged&&BRepReconstruction::equivalent(reference.shape,source),"Current notch cannot activate Move Face: "+reference.message);
            }
            const auto moved=moveThroughHole(source,find(source,17),delta.Transformed(placement));
            require(bool(moved),"Repeated notch move failed (variant "+std::to_string(variant)+", x="+std::to_string(x)+", y="+std::to_string(y)+"): "+moved.message);
            x+=delta.X();y+=delta.Y();const auto expected=BRepBuilderAPI_Transform(oracle(x,y),placement,true).Shape();
            require(BRepReconstruction::equivalent(moved.shape,expected),"Notch movement changed independent boss/hole/planar material");
            const double d=std::clamp(std::min({x,163-x,y,80-y}),-17.,17.);
            const double cutArea=17*17*(pi/2+std::asin(d/17))+d*std::sqrt(std::max(0.,17*17-d*d));
            const double bossArea=variant==1?18*18*(pi/2+std::asin(5./18))+5*std::sqrt(18*18-25):pi*18*18;
            certified(moved.shape,163*80*60-(variant==2?23*15*60:0)-pi*7*7*60-cutArea*60+bossArea*55);
            near(moved.radius,17,"Notch radius changed");near(moved.height,60,"Notch axial span changed");
            require(moved.axis.Direction().IsParallel(gp_Dir(0,0,1).Transformed(placement),1.e-8),"Notch axis direction changed");
            for(int i=-20;i<190;i+=11) for(int j=-5;j<90;j+=11) for(double z:{-1.,10.,59.,61.,90.,114.,116.}) {
                const double px=i+.37,py=j+.61;
                const bool bodyIn=px>0&&px<163&&py>0&&py<80&&z>0&&z<60&&
                    !(variant==2&&px>140&&py>65)&&std::hypot(px-90,py-65)>7&&std::hypot(px-x,py-y)>17;
                const bool bossIn=std::hypot(px-bossX,py-36)<18&&z>60&&z<115&&(variant!=1||px<163);
                BRepClass3d_SolidClassifier c(moved.shape,gp_Pnt(px,py,z).Transformed(placement),1.e-7);
                require(c.State()==(bodyIn||bossIn?TopAbs_IN:TopAbs_OUT),"Notch analytic occupancy mismatch");
            }
            require(serialized(source)==stamp,"Notch movement mutated the input B-Rep");source=moved.shape;
            if(x==0&&y==36) open=source;
        }
        // The unaffected boss still supports its existing planar height edit;
        // complete interior bosses also retain lateral translation.
        TopoDS_Face cap;
        for(TopExp_Explorer it(open,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Plane&&s.Plane().Distance(gp_Pnt(bossX,36,115).Transformed(placement))<1.e-6&&
               s.Plane().Axis().Direction().IsParallel(gp_Dir(0,0,1).Transformed(placement),1.e-8)) {cap=f;break;}
        }
        QString reason;const auto taller=MoveFaceGeometry::move(open,cap,1,reason);
        require(!taller.IsNull(),"Unchanged boss cap became uneditable: "+reason.toStdString());
        const auto openTool=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,36,0),gp_Dir(0,0,1)),17,60).Shape();
        const auto expectedTaller=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,feature(bossX,56)),openTool);
        require(BRepReconstruction::equivalent(taller,BRepBuilderAPI_Transform(expectedTaller,placement,true).Shape()),"Boss height edit changed the open notch");
        if(variant==0) {
            const auto movedBoss=moveBoss(open,find(open,18),gp_Vec(-3,0,0),BossBoundaryMode::Extend);
            const auto expectedBoss=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,feature(118,55)),openTool);
            require(bool(movedBoss)&&BRepReconstruction::equivalent(movedBoss.shape,expectedBoss),"Unchanged complete boss lost lateral Move Face or changed the notch");
        }
        const auto stamp=serialized(open);
        const auto corner=moveThroughHole(open,find(open,17),gp_Vec(0,-31,0).Transformed(placement));
        require(bool(corner)&&BRepReconstruction::equivalent(corner.shape,BRepBuilderAPI_Transform(oracle(0,5),placement,true).Shape()),
            "Planar-rim corner transition did not preserve the independently clipped cylinder material");
        const auto cornerReturn=moveThroughHole(corner.shape,find(corner.shape,17),gp_Vec(0,31,0).Transformed(placement));
        require(bool(cornerReturn)&&BRepReconstruction::equivalent(cornerReturn.shape,open),"Current multi-plane cylindrical trims could not move back from the corner");
        for(const auto destination:{gp_Pnt(90,65,0),gp_Pnt(bossX,36,0)}) {
            const auto rejected=moveThroughHole(open,find(open,17),gp_Vec(gp_Pnt(0,36,0),destination).Transformed(placement));
            require(!rejected&&rejected.shape.IsNull()&&!rejected.message.empty()&&serialized(open)==stamp,"Ambiguous feature interaction was accepted or changed input");
        }
        require(!moveThroughHole(open,find(open,17),gp_Vec(0,0,1).Transformed(placement)),"Axial notch movement accepted");
        const auto exited=moveThroughHole(open,find(open,17),gp_Vec(-40,0,0).Transformed(placement));
        require(bool(exited)&&exited.code==Code::HoleExited&&BRepReconstruction::equivalent(exited.shape,BRepBuilderAPI_Transform(body,placement,true).Shape()),"Exited notch did not restore certified material");
        // Imported/current geometry needs no prior operation state.
        const auto imported=BRepBuilderAPI_Transform(oracle(0,36),placement,true).Shape();
        const auto independent=moveThroughHole(imported,find(imported,17),gp_Vec(0,5,0).Transformed(placement));
        require(bool(independent)&&BRepReconstruction::equivalent(independent.shape,BRepBuilderAPI_Transform(oracle(0,41),placement,true).Shape()),"Notch recognition depends on prior operations");
        const auto patch=find(open,17);const BRepAdaptor_Surface surface(patch);
        const double u=surface.FirstUParameter()+.37*(surface.LastUParameter()-surface.FirstUParameter());
        BRepFeat_SplitShape split(open);split.Add(BRepBuilderAPI_MakeEdge(surface.Value(u,surface.FirstVParameter()),surface.Value(u,surface.LastVParameter())).Edge(),patch);split.Build();
        require(split.IsDone(),"Cannot split notch mantle fixture");
        TopTools_IndexedMapOfShape beforeFaces,afterFaces;TopExp::MapShapes(open,TopAbs_FACE,beforeFaces);TopExp::MapShapes(split.Shape(),TopAbs_FACE,afterFaces);
        require(afterFaces.Extent()>beforeFaces.Extent(),"Notch fixture did not create split topology");
        const auto splitResult=moveThroughHole(split.Shape(),find(split.Shape(),17),gp_Vec(0,3,0).Transformed(placement));
        require(bool(splitResult)&&BRepReconstruction::equivalent(splitResult.shape,BRepBuilderAPI_Transform(oracle(0,39),placement,true).Shape()),"Split notch mantle did not reconstruct");
    }
}
void repeatedBossTests() {
    const auto find=[](const TopoDS_Shape& shape,double radius) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return f;
        }return TopoDS_Face();
    };
    for(bool rotated:{false,true}) for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        const auto stock=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BRepPrimAPI_MakeBox(163,80,60).Shape(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,0),gp_Dir(0,0,1)),17,60).Shape());
        const auto body=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(90,65,60),gp_Dir(0,0,1)),7,20).Shape());
        const auto oracle=[&](double x) {
            auto boss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,36,60),gp_Dir(0,0,1)),18,55).Shape();
            if(policy==BossBoundaryMode::Trim) boss=BooleanGeometry::combine<BRepAlgoAPI_Common>(boss,BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,55).Shape());
            return BooleanGeometry::combine<BRepAlgoAPI_Fuse>(body,boss);
        };
        gp_Trsf placement;if(rotated) {placement.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.57);placement.SetTranslationPart(gp_Vec(200,-80,43));}
        auto source=BRepBuilderAPI_Transform(oracle(121),placement,true).Shape();double x=121;
        for(double destination:{158.,166.,170.,158.,121.,158.}) {
            const auto stamp=serialized(source);
            const auto reference=moveBoss(source,find(source,18),gp_Vec(),policy);
            require(bool(reference)&&reference.code==Code::Unchanged,"Boundary boss activation failed: "+reference.message);
            const auto moved=moveBoss(source,find(source,18),gp_Vec(destination-x,0,0).Transformed(placement),policy);
            require(bool(moved),"Repeated boss move failed at "+std::to_string(destination)+": "+moved.message);
            require(BRepReconstruction::equivalent(moved.shape,BRepBuilderAPI_Transform(oracle(destination),placement,true).Shape()),"Repeated boss changed independent hole/boss material");
            const double a=std::clamp(163-destination,-18.,18.);
            const double area=policy==BossBoundaryMode::Trim?324*(pi/2+std::asin(a/18))+a*std::sqrt(std::max(0.,324-a*a)):pi*324;
            certified(moved.shape,163*80*60-pi*289*60+pi*49*20+area*55);
            near(moved.radius,18,"Repeated boss changed radius");near(moved.height,55,"Repeated boss changed height");
            require(serialized(source)==stamp,"Repeated boss mutated source");source=moved.shape;x=destination;
        }
        for(const auto delta:{gp_Vec(70,0,0),gp_Vec(0,40,0),gp_Vec(-104,0,0),gp_Vec(0,0,1)}) {
            const auto stamp=serialized(source);const auto rejected=moveBoss(source,find(source,18),delta.Transformed(placement),policy);
            require(!rejected&&rejected.shape.IsNull()&&!rejected.message.empty()&&serialized(source)==stamp,"Ambiguous boss destination accepted or mutated source: "+std::to_string(delta.X())+","+std::to_string(delta.Y())+", trim="+std::to_string(policy==BossBoundaryMode::Trim));
        }
    }
}
void repeatedBossDetailTests() {
    const auto find=[](const TopoDS_Shape& shape) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-18)<1.e-7) return f;
        }return TopoDS_Face();
    };
    auto stock=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BRepPrimAPI_MakeBox(163,80,60).Shape(),BRepPrimAPI_MakeBox(gp_Pnt(0,65,0),20,15,60).Shape());
    stock=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,0),gp_Dir(0,0,1)),17,60).Shape());
    const auto boss=[](double x) {return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,36,115),gp_Dir(0,0,-1)),18,55).Shape();};
    const auto clipped=[&](double x){return BooleanGeometry::combine<BRepAlgoAPI_Common>(boss(x),BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,55).Shape());};
    for(bool trimSource:{false,true}) for(auto policy:{BossBoundaryMode::Trim,BossBoundaryMode::Extend}) {
        // Imported topology, reversed axis, and a split current mantle. Switching
        // policies uses current support geometry, without remembered Trim state.
        auto source=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,trimSource?clipped(158):boss(158));
        const auto patch=find(source);const BRepAdaptor_Surface s(patch);const double u=s.FirstUParameter()+.37*(s.LastUParameter()-s.FirstUParameter());
        BRepFeat_SplitShape split(source);split.Add(BRepBuilderAPI_MakeEdge(s.Value(u,s.FirstVParameter()),s.Value(u,s.LastVParameter())).Edge(),patch);split.Build();
        require(split.IsDone(),"Cannot split boundary boss mantle");source=split.Shape();
        const auto stamp=serialized(source);
        const auto reference=moveBoss(source,find(source),gp_Vec(),policy);
        require(bool(reference)&&reference.code==Code::Unchanged&&BRepReconstruction::equivalent(reference.shape,source),"Zero boss recognition changed current material");
        double x=158;
        for(double destination:{166.,121.}) {
            const auto result=moveBoss(source,find(source),gp_Vec(destination-x,0,0),policy);
            require(bool(result),"Imported/split/reversed boss failed: "+result.message);
            const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,policy==BossBoundaryMode::Trim?clipped(destination):boss(destination));
            require(BRepReconstruction::equivalent(result.shape,expected),"Imported repeated boss changed unrelated nonrectangular support");
            for(int i=0;i<190;i+=13) for(int j=0;j<80;j+=13) for(double z:{15.,59.,61.,90.,114.,116.}) {
                const double px=i+.27,py=j+.41;
                const bool body=px<163&&z<60&&!(px<20&&py>65)&&std::hypot(px-54,py-36)>17;
                const bool feature=std::hypot(px-destination,py-36)<18&&z>60&&z<115&&(policy==BossBoundaryMode::Extend||px<163);
                BRepClass3d_SolidClassifier c(result.shape,gp_Pnt(px,py,z),1.e-7);
                require(c.State()==(body||feature?TopAbs_IN:TopAbs_OUT),"Repeated boss independent occupancy mismatch");
            }
            require(result.axis.Direction().IsParallel(gp_Dir(0,0,1),1.e-8),"Repeated boss changed axis");
            if(x==158) require(serialized(source)==stamp,"Imported boss input mutated");source=result.shape;x=destination;
        }
    }
}
void boundaryPullGapTests() {
    const auto find=[](const TopoDS_Shape& shape,double radius) {for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return f;}return TopoDS_Face();};
    const auto base=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(BRepPrimAPI_MakeBox(163,80,60).Shape(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,0),gp_Dir(0,0,1)),17,60).Shape()),BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(90,65,60),gp_Dir(0,0,1)),7,20).Shape());
    for(bool trim:{false,true}) for(bool placed:{false,true}) {
        const double x=trim?158:166;gp_Trsf placement;if(placed) {placement.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.43);placement.SetTranslationPart(gp_Vec(140,-60,35));}
        const auto oracle=[&](double r,double h) {auto boss=BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,36,60),gp_Dir(0,0,1)),r,h).Shape();if(trim) boss=BooleanGeometry::combine<BRepAlgoAPI_Common>(boss,BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,h).Shape());return BRepBuilderAPI_Transform(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(base,boss),placement,true).Shape();};
        auto source=oracle(18,55);double radius=18,height=55;
        const auto cap=[&](const TopoDS_Shape& shape,double h) {for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);if(s.GetType()!=GeomAbs_Plane) continue;auto n=s.Plane().Axis().Direction();if(f.Orientation()==TopAbs_REVERSED) n.Reverse();if(n.IsEqual(gp_Dir(0,0,1).Transformed(placement),1.e-8)&&s.Plane().Distance(gp_Pnt(x,36,60+h).Transformed(placement))<1.e-6) return f;}return TopoDS_Face();};
        const auto verify=[&](const TopoDS_Shape& shape,double r,double h) {require(BRepReconstruction::equivalent(shape,oracle(r,h)),"Boundary Pull changed unrelated hole/boss material");const double a=std::min(5.,r);const double area=trim?r*r*(pi/2+std::asin(a/r))+a*std::sqrt(std::max(0.,r*r-a*a)):pi*r*r;certified(shape,163*80*60-pi*289*60+pi*49*20+area*h);for(int i=0;i<190;i+=17) for(int j=0;j<80;j+=17) for(double z:{15.,59.,61.,85.,110.,119.}) {const double px=i+.27,py=j+.41;const bool body=px<163&&z<60&&std::hypot(px-54,py-36)>17;const bool other=std::hypot(px-90,py-65)<7&&z>60&&z<80;const bool boss=std::hypot(px-x,py-36)<r&&z>60&&z<60+h&&(!trim||px<163);BRepClass3d_SolidClassifier c(shape,gp_Pnt(px,py,z).Transformed(placement),1.e-7);require(c.State()==(body||other||boss?TopAbs_IN:TopAbs_OUT),"Boundary Pull independent occupancy mismatch");}};
        if(!trim) for(double r:{20.,16.,12.}) {const auto stamp=serialized(source);const auto result=resizeRadius(source,find(source,radius),r);require(bool(result),"Extend radius gap remains: "+result.message);verify(result.shape,r,height);require(serialized(source)==stamp,"Extend radius mutated source");source=result.shape;radius=r;}
        for(double h:{62.,40.,57.}) {const auto target=cap(source,height);const auto reference=bossHeightReference(source,target);require(bool(reference)&&std::abs(reference.height-height)<1.e-6,"Boss cap height reference failed: "+reference.message);const auto stamp=serialized(source);const auto result=resizeBossHeight(source,target,h);require(bool(result),"Boundary boss height failed (trim="+std::to_string(trim)+", placed="+std::to_string(placed)+", height="+std::to_string(h)+"): "+result.message);verify(result.shape,radius,h);require(serialized(source)==stamp,"Boss height mutated source");source=result.shape;height=h;}
        const auto stamp=serialized(source);for(double h:{0.,-.1,std::numeric_limits<double>::quiet_NaN()}) {const auto result=resizeBossHeight(source,cap(source,height),h);require(!result&&result.shape.IsNull()&&!result.message.empty()&&serialized(source)==stamp,"Invalid height was accepted or mutated source");}
        if(!trim) {const auto detached=resizeRadius(source,find(source,radius),2);require(!detached&&detached.shape.IsNull()&&!detached.message.empty(),"Detached overhang radius accepted");}
        // Both split mantle and cap patches are current topology, not features.
        const auto mantle=find(source,radius);const BRepAdaptor_Surface wall(mantle);const double u=wall.FirstUParameter()+.37*(wall.LastUParameter()-wall.FirstUParameter());
        BRepFeat_SplitShape split(source);split.Add(BRepBuilderAPI_MakeEdge(wall.Value(u,wall.FirstVParameter()),wall.Value(u,wall.LastVParameter())).Edge(),mantle);split.Build();require(split.IsDone(),"Cannot split Pull mantle");const auto resized=resizeRadius(split.Shape(),find(split.Shape(),radius),radius+1);require(bool(resized),"Split mantle radial Pull failed: "+resized.message);verify(resized.shape,radius+1,height);
    }
}
void radialPullTests() {
    const auto stock=BRepPrimAPI_MakeBox(163,80,60).Shape();
    const auto bore=[](double r){return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,-10),gp_Dir(0,0,1)),r,80).Shape();};
    const auto boss=[](double x,double r){return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,36,60),gp_Dir(0,0,1)),r,55).Shape();};
    const auto original=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(17)),boss(121,18));
    const auto face=[](const TopoDS_Shape& shape,double r) {
        for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
            const auto f=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(f);
            if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-r)<1.e-7) return f;
        }return TopoDS_Face();
    };
    const auto trimmed=moveBoss(original,face(original,18),gp_Vec(37,0,0),BossBoundaryMode::Trim);
    require(bool(trimmed),"Cannot construct post-Trim radius fixture");
    const auto clip=[&](double r) {
        if(r<=5) return boss(158,r);
        return BooleanGeometry::combine<BRepAlgoAPI_Common>(boss(158,r),BRepPrimAPI_MakeBox(gp_Pnt(0,0,60),163,80,55).Shape());
    };
    for(bool partial:{false,true}) for(double r:{4.,5.,5.1,16.,20.,24.}) {
        const auto source=partial?trimmed.shape:original;const auto stamp=serialized(source);
        const auto result=resizeRadius(source,face(source,18),r);
        require(bool(result),"Radius reconstruction failed: "+result.message);
        const auto feature=partial?clip(r):boss(121,r);
        const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(17)),feature);
        require(BRepReconstruction::equivalent(result.shape,expected),"Radial reconstruction changed unrelated material");
        const double a=std::min(r,5.);
        const double area=partial?r*r*(pi/2+std::asin(a/r))+a*std::sqrt(std::max(0.,r*r-a*a)):pi*r*r;
        certified(result.shape,163*80*60-pi*17*17*60+area*55);
        for(double x:{10.23,54.23,120.23,140.23,150.23,157.23,162.23,165.23})
            for(double y:{10.31,20.31,35.31,45.31,60.31}) for(double z:{10.,59.5,60.5,100.,114.5,116.}) {
                const bool body=x<163&&z<60&&std::hypot(x-54,y-36)>17;
                const bool featureIn=std::hypot(x-(partial?158:121),y-36)<r&&z>60&&z<115&&(!partial||x<163);
                BRepClass3d_SolidClassifier c(result.shape,gp_Pnt(x,y,z),1.e-7);
                require(c.State()==(body||featureIn?TopAbs_IN:TopAbs_OUT),"Radial analytic occupancy mismatch");
            }
        require(serialized(source)==stamp,"Radial edit mutated input");
        // A reconstructed partial or now-complete mantle remains editable.
        const auto repeated=resizeRadius(result.shape,face(result.shape,r),r+1);
        if(partial&&r==5) require(bool(repeated)&&BRepReconstruction::equivalent(repeated.shape,BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(17)),boss(158,6))),"A current full boss did not grow as a full supported overhang without remembered Trim history");
        else require(bool(repeated),"Repeated radial edit failed (partial="+std::to_string(partial)+", R="+std::to_string(r)+"): "+repeated.message);
    }
    const auto stamp=serialized(trimmed.shape);
    for(double r:{0.,.005,40.,100.,std::numeric_limits<double>::quiet_NaN()}) {
        const auto rejected=resizeRadius(trimmed.shape,face(trimmed.shape,18),r);
        require(!rejected&&rejected.shape.IsNull()&&!rejected.message.empty()&&serialized(trimmed.shape)==stamp,"Invalid/unsupported radial edit changed input");
    }
    for(double r:{15.,20.}) {
        const auto resized=resizeRadius(trimmed.shape,face(trimmed.shape,17),r);
        const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(r)),clip(18));
        require(bool(resized)&&BRepReconstruction::equivalent(resized.shape,expected),"Independent through-hole radius edit changed trimmed boss");
        certified(resized.shape,volume(expected));
    }
    const auto overhang=moveBoss(original,face(original,18),gp_Vec(45,0,0),BossBoundaryMode::Extend);
    require(bool(overhang),"Cannot create Extend radial source");const auto overhangResize=resizeRadius(overhang.shape,face(overhang.shape,18),20);
    require(bool(overhangResize)&&BRepReconstruction::equivalent(overhangResize.shape,BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(17)),boss(166,20))),"Extend radius reconstruction changed surrounding stock");
    const auto notch=moveThroughHole(original,face(original,17),gp_Vec(-54,0,0));
    require(bool(notch),"Cannot construct planar-trim notch for radial reconstruction");
    const auto notchStamp=serialized(notch.shape);const auto resizedNotch=resizeRadius(notch.shape,face(notch.shape,17),20);
    const auto expectedNotch=BooleanGeometry::combine<BRepAlgoAPI_Cut>(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,boss(121,18)),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,36,-10),gp_Dir(0,0,1)),20,80).Shape());
    require(bool(resizedNotch)&&BRepReconstruction::equivalent(resizedNotch.shape,expectedNotch)&&serialized(notch.shape)==notchStamp,
        "Planar-rim notch resize failed to preserve its actual exterior material trim");
    certified(resizedNotch.shape,163*80*60-pi*20*20*60/2+pi*18*18*55);
    const auto blind=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(54,36,20),gp_Dir(0,0,1)),17,40).Shape());
    require(!resizeRadius(blind,face(blind,17),20),"Uncertified blind-hole closure was accepted");
    gp_Trsf rotated;rotated.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.53);rotated.SetTranslationPart(gp_Vec(120,-74,93));
    const auto placed=BRepBuilderAPI_Transform(trimmed.shape,rotated,true).Shape();
    const auto result=resizeRadius(placed,face(placed,18),20);
    const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,bore(17)),clip(20));
    require(bool(result)&&BRepReconstruction::equivalent(result.shape,BRepBuilderAPI_Transform(expected,rotated,true).Shape()),"Transformed radial reconstruction failed");
}

// B4 named refusal predicates. Each extracted certificate in
// reconstructPlanarRimHole must surface its own diagnostic byte-for-byte through
// every public entry point, with a null shape and an untouched source. The
// Delete Face composition additionally proves that a predicate returning the
// caller's own refusal hands it back unmodified.
void rimRefused(const Result& result,Status status,Code code,const std::string& message,const char* context) {
    require(!result&&result.shape.IsNull(),std::string("Rim predicate returned geometry: ")+context);
    require(result.status==status,std::string("Wrong rim refusal category (")+context+"): "+result.message);
    require(result.code==code,std::string("Wrong rim refusal code (")+context+"): "+result.message);
    require(result.message==message,std::string("Wrong rim refusal diagnostic (")+context+"): "+result.message);
}
TopoDS_Face planeAt(const TopoDS_Shape& shape,double z) {
    for(TopExp_Explorer f(shape,TopAbs_FACE);f.More();f.Next()) {
        const auto face=TopoDS::Face(f.Current());const BRepAdaptor_Surface s(face);
        if(s.GetType()==GeomAbs_Plane&&std::abs(s.Plane().Location().Z()-z)<1.e-7) return face;
    }
    return {};
}
void slabOccupancy(const TopoDS_Shape& shape,double height) {
    // Box 100x80xheight minus the stationary Ø20 hole at (30,40): independent
    // analytic membership, including the region the moved plane grew or shrank.
    for(int i=-1;i<=21;++i) for(int j=-1;j<=17;++j) for(double z:{-1.,7.,height-7.,height+1.}) {
        const double x=i*5.+.37,y=j*5.+.61;
        const double r2=(x-30)*(x-30)+(y-40)*(y-40);
        if(std::abs(r2-100)<1.e-5) continue;
        const bool in=x>0&&x<100&&y>0&&y<80&&z>0&&z<height&&r2>100;
        BRepClass3d_SolidClassifier c(shape,gp_Pnt(x,y,z),1.e-7);
        require(c.State()==(in?TopAbs_IN:TopAbs_OUT),"Planar rim edit occupancy mismatch");
    }
}
void planarRimContractTests() {
    const auto blind=BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,10),gp_Dir(0,0,1)),10,25).Shape());
    const auto crossing=BooleanGeometry::combine<BRepAlgoAPI_Cut>(fixture(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(38,40,-5),gp_Dir(0,0,1)),5,40).Shape());
    const auto bothAxial="Current rim supports do not bound the cylindrical void in both axial directions.";
    const auto curvedRim="Cylindrical hole reconstruction needs planar rim supports; a curved intersection needs another material certificate.";
    const auto check=[&](const TopoDS_Shape& source,const std::string& diagnostic,const char* context) {
        const auto stamp=serialized(source);
        const auto lateral=moveThroughHole(source,mantle(source),gp_Vec(5,0,0));
        rimRefused(lateral,Status::Unsupported,Code::UnsupportedFeature,diagnostic,context);
        require(serialized(source)==stamp,"Rim predicate refusal mutated the source");
        const auto radial=resizeRadius(source,mantle(source),12);
        rimRefused(radial,Status::Unsupported,Code::UnsupportedFeature,diagnostic,"Radial Pull on the same wall");
        require(serialized(source)==stamp,"Radial rim predicate refusal mutated the source");
        for(const double offset:{-5.,5.}) {
            const auto planar=movePlanarPreservingExterior(source,planeAt(source,30),offset);
            rimRefused(planar,Status::Unsupported,Code::UnsupportedFeature,diagnostic,"Planar support edit beside the same wall");
            require(serialized(source)==stamp,"Planar rim predicate refusal mutated the source");
        }
    };
    check(blind,bothAxial,"Move through a one-rim wall");
    check(crossing,curvedRim,"Move through a curved-rim wall");
    // The wall-normal predicate returns the Delete Face caller's own refusal
    // verbatim; the composed diagnostic must still carry both certificates.
    {
        const auto stamp=serialized(blind);BRepReconstruction::Result removal;QString error;
        require(!removeBoundaryFeature(blind,mantle(blind),removal,error),"One-rim wall was deleted without a certificate");
        const auto text=error.toStdString();
        require(text.find("Selected wall is not an outward boss material boundary.")!=std::string::npos,
            "Wall-normal predicate did not return the caller's boss refusal: "+text);
        require(text.find(bothAxial)!=std::string::npos,"Delete Face lost the rim-support certificate: "+text);
        require(removal.solid.IsNull(),"Failed Delete Face returned geometry");
        require(serialized(blind)==stamp,"Failed Delete Face mutated the source");
    }
    // The planar rim edit itself: the selected support moves, the cylindrical
    // opening stays where it is and its rims are re-intersected at the new plane.
    const auto source=fixture();
    for(const double offset:{-5.,5.,20.}) {
        const auto stamp=serialized(source);const auto height=30+offset;
        const auto moved=movePlanarPreservingExterior(source,planeAt(source,30),offset);
        require(bool(moved),"Planar rim edit refused: "+moved.message);
        require(moved.code==Code::Moved,"Wrong planar rim edit code: "+moved.message);
        require(moved.message=="Planar support moved with stationary cylindrical rims re-intersected.","Wrong planar rim edit diagnostic: "+moved.message);
        near(moved.radius,10,"Planar rim edit changed the stationary hole radius");
        near(moved.height,height,"Planar rim edit reported the wrong axial span");
        certified(moved.shape,100*80*height-100*pi*height);
        slabOccupancy(moved.shape,height);
        require(serialized(source)==stamp,"Planar rim edit mutated the source");
    }
    // An open notch keeps its exterior material trim while its support moves.
    const auto notch=BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,40,-5),gp_Dir(0,0,1)),10,40).Shape());
    for(const double offset:{-5.,5.}) {
        const auto stamp=serialized(notch);const auto height=30+offset;
        const auto moved=movePlanarPreservingExterior(notch,planeAt(notch,30),offset);
        require(bool(moved),"Open-notch planar rim edit refused: "+moved.message);
        certified(moved.shape,100*80*height-50*pi*height);
        for(const std::array<double,3>& p:{std::array<double,3>{2,40,height/2},std::array<double,3>{-2,40,height/2}}) {
            BRepClass3d_SolidClassifier c(moved.shape,gp_Pnt(p[0],p[1],p[2]),1.e-7);
            require(c.State()==TopAbs_OUT,"Open-notch rim edit closed its exterior trim");
        }
        BRepClass3d_SolidClassifier kept(moved.shape,gp_Pnt(12,40,height/2),1.e-7);
        require(kept.State()==TopAbs_IN,"Open-notch rim edit removed unrelated stock");
        require(serialized(notch)==stamp,"Open-notch planar rim edit mutated the source");
    }
    // The source-validity certificate: a shape the kernel cannot certify as one
    // closed solid with one shell is refused before its cylinder is inspected.
    // The fused island floats inside the void, so the source keeps two shells.
    const auto island=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(fixture(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,0),gp_Dir(0,0,1)),5,30).Shape());
    {
        int shells=0;
        for(TopExp_Explorer s(island,TopAbs_SHELL);s.More();s.Next()) ++shells;
        require(shells==2,"Island fixture does not carry two shells");
        const auto stamp=serialized(island);
        const auto sourceCertificate="Source must be one closed manifold solid with one shell.";
        for(const double offset:{5.,25.}) {
            const auto lateral=moveThroughHole(island,mantle(island),gp_Vec(offset,0,0));
            rimRefused(lateral,Status::InvalidInput,Code::InvalidSource,sourceCertificate,
                "Move through a two-shell source");
            require(serialized(island)==stamp,"Source-validity refusal mutated the source");
        }
        // The radial entry names the same condition through its own neighborhood
        // predicate, with its own wording.
        const auto radial=resizeRadius(island,mantle(island),12);
        rimRefused(radial,Status::Unsupported,Code::UnsupportedFeature,
            "Cylinder recognized, but its current neighborhood cannot be certified: Neighborhood needs one valid closed solid and shell.",
            "Radial Pull on the same two-shell source");
        require(serialized(island)==stamp,"Radial neighborhood refusal mutated the source");
        const auto planar=movePlanarPreservingExterior(island,planeAt(island,30),-5.);
        rimRefused(planar,Status::Unsupported,Code::UnsupportedStock,
            "No certified unaffected stock slab with exterior features was found.","Planar support edit on the same two-shell source");
        require(serialized(island)==stamp,"Planar refusal mutated the source");
    }
    // Refusals stay specific and atomic: a wall whose through-hole cannot be
    // translated still certifies a radius change, a support move and a Delete Face.
    const auto barrel=BooleanGeometry::combine<BRepAlgoAPI_Cut>(fixture(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,12),gp_Dir(0,0,1)),14,6).Shape());
    {
        const auto stamp=serialized(barrel);
        for(const double offset:{5.,25.}) {
            const auto lateral=moveThroughHole(barrel,mantle(barrel),gp_Vec(offset,0,0));
            rimRefused(lateral,Status::Failure,Code::InvalidResult,
                "Local hole reconstruction introduced an unintended boundary support.","Move through a coaxially trimmed wall");
            require(serialized(barrel)==stamp,"Scoped boundary-support refusal mutated the source");
        }
        const auto radial=resizeRadius(barrel,mantle(barrel),12);
        require(bool(radial),"Radius change refused on a wall whose move is refused: "+radial.message);
        require(radial.message=="Cylinder radius reconstructed from current rims, material and planar trims.",
            "Wrong radius diagnostic: "+radial.message);
        require(!radial.shape.IsNull(),"Certified radius change returned no geometry");
        double radialVolume=0;
        require(BRepReconstruction::validSolid(radial.shape,radialVolume),"Coaxially trimmed radius change is not a certified solid");
        const auto planar=movePlanarPreservingExterior(barrel,planeAt(barrel,30),-5.);
        require(bool(planar),"Support move refused on a wall whose move is refused: "+planar.message);
        require(planar.message=="Planar support moved with stationary cylindrical rims re-intersected.",
            "Wrong planar diagnostic: "+planar.message);
        BRepReconstruction::Result removal;QString error;
        require(removeBoundaryFeature(barrel,mantle(barrel),removal,error),
            "Delete Face refused on a wall whose move is refused: "+error.toStdString());
        require(!removal.solid.IsNull(),"Successful Delete Face returned no geometry");
        require(serialized(barrel)==stamp,"Scoped refusal or acceptance mutated the source");
    }
    // Two parallel through-holes: the shifted footprint is certified while it
    // keeps clear of the unselected feature, and the contact case names the
    // interaction that blocks it.
    const auto twin=BooleanGeometry::combine<BRepAlgoAPI_Cut>(fixture(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(60,40,-5),gp_Dir(0,0,1)),10,40).Shape());
    {
        const auto stamp=serialized(twin);
        const auto moved=moveThroughHole(twin,mantle(twin),gp_Vec(5,0,0));
        require(bool(moved),"Parallel-hole move refused: "+moved.message);
        require(moved.code==Code::Moved,"Wrong parallel-hole move code: "+moved.message);
        require(moved.message=="Through-hole translated successfully.","Wrong parallel-hole diagnostic: "+moved.message);
        const auto expected=BooleanGeometry::combine<BRepAlgoAPI_Cut>(
            BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
                BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(35,40,-5),gp_Dir(0,0,1)),10,40).Shape()),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(60,40,-5),gp_Dir(0,0,1)),10,40).Shape());
        near(volume(moved.shape),volume(expected),"Parallel-hole move did not match the shifted hole geometry");
        near(moved.radius,10,"Parallel-hole move changed the reported radius");
        near(moved.height,30,"Parallel-hole move changed the reported height");
        require(serialized(twin)==stamp,"Parallel-hole move mutated the source");
        for(const double offset:{10.,25.}) {
            const auto refused=moveThroughHole(twin,mantle(twin),gp_Vec(offset,0,0));
            rimRefused(refused,Status::Failure,Code::InteractingFeatures,
                "Translated footprint overlaps or touches an unselected feature; original Part was kept.",
                "Move whose footprint touches an unselected hole");
            require(serialized(twin)==stamp,"Interaction refusal mutated the source");
        }
    }
    // The remaining refusal arms inside reconstructPlanarRimHole (finite void bounds
    // against the requested cylinder, wall coverage, extra cylindrical trims,
    // intersection solvability, removed-material verification, unintended analytic
    // boundary surface, vanished support) carry no exact-message test here. Whether
    // any public entry reaches them was not measured in this round; B9 owns that
    // per-arm work under exception B4-EX1 (docs/ROADMAP.md).
}

CylindricalHoleRecognition::Result measuredRecognition(const TopoDS_Shape& shape, const TopoDS_Face& wall) {
    BRepTiming::Scope timing("Hole.recognize");
    return CylindricalHoleRecognition::recognize(shape, wall);
}

// A Measure.Volume event names the caller's input. Integrate.Volume.GK
// can instead name a temporary solids compound. Correlate by the full
// measurement frame path, never by matching values or copy provenance.
void reportVolumes(const char* label) {
    if (!BRepTiming::enabled) return;
    if (BRepTiming::detailed) {
        for (const auto& event : BRepTiming::details) {
            if (event.kind != "Measure.Volume" || !event.a) continue;
            const auto& input = BRepTiming::shapes.at(event.a - 1);
            TopTools_IndexedMapOfShape faces, edges;
            TopExp::MapShapes(input, TopAbs_FACE, faces);
            TopExp::MapShapes(input, TopAbs_EDGE, edges);
            int planes = 0, cylinders = 0, splines = 0, knots = 0;
            for (int i = 1; i <= faces.Extent(); ++i) {
                const auto face = TopoDS::Face(faces(i));
                const auto type = BRepAdaptor_Surface(face).GetType();
                planes += type == GeomAbs_Plane;
                cylinders += type == GeomAbs_Cylinder;
                for (TopExp_Explorer it(face, TopAbs_EDGE); it.More(); it.Next()) {
                    const BRepAdaptor_Curve2d curve(TopoDS::Edge(it.Current()), face);
                    if (curve.GetType() == GeomAbs_BSplineCurve) {
                        ++splines;
                        knots += curve.BSpline()->NbKnots();
                    }
                }
            }
            std::cout << "INPUT|" << label << "|" << event.a << "|" << planes << "|" << cylinders
                      << "|" << edges.Extent() << "|" << splines << "|" << knots << "|" << event.path << '\n';
        }
    }
    BRepTiming::report(std::cout, label);
}

// Phase 6B: exact-diameter resize of a certified cylindrical through-hole.
// Every expectation is independent of the implementation: the same material
// rebuilt with a plain Boolean, BRepClass3d membership on a fixed grid, and
// the analytic volume of that expected solid.
// The hole whose occupancy is expected: its plan centre and its radius. Named
// fields, so the three plan numbers cannot be transposed at a call site.
struct ResizedHole {
    double cx;
    double cy;
    double radius;
};
void resizeOccupancy(const TopoDS_Shape& shape,const ResizedHole& hole,const gp_Trsf& transform=gp_Trsf()) {
    const double cx=hole.cx;
    const double cy=hole.cy;
    const double radius=hole.radius;
    for(int i=-1;i<=21;++i) for(int j=-1;j<=17;++j) for(double z:{-1.,7.,23.,31.}) {
        const double x=i*5.+.37,y=j*5.+.61;
        const double r2=(x-cx)*(x-cx)+(y-cy)*(y-cy);
        if(std::abs(r2-radius*radius)<1.e-5) continue;
        const bool in=x>0&&x<100&&y>0&&y<80&&z>0&&z<30&&r2>radius*radius;
        BRepClass3d_SolidClassifier c(shape,gp_Pnt(x,y,z).Transformed(transform),1.e-7);
        require(c.State()==(in?TopAbs_IN:TopAbs_OUT),"Resize analytic occupancy mismatch");
    }
}
TopoDS_Face wallAt(const TopoDS_Shape& shape,double radius) {
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
        const auto face=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(face);
        if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-7) return face;
    }
    return {};
}
int cylindersAt(const TopoDS_Shape& shape,double radius) {
    int found=0;
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()) {
        const auto face=TopoDS::Face(it.Current());const BRepAdaptor_Surface s(face);
        if(s.GetType()==GeomAbs_Cylinder&&std::abs(s.Cylinder().Radius()-radius)<1.e-6) ++found;
    }
    return found;
}

void holeResizeTests() {
    const auto stock=block();
    const auto drill=[](const TopoDS_Shape& part,double cx,double cy,double radius) {
        return BooleanGeometry::combine<BRepAlgoAPI_Cut>(part,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(cx,cy,-5),gp_Dir(0,0,1)),radius,40).Shape());
    };
    const auto source=fixture();const auto wall=mantle(source);const auto stamp=serialized(source);
    // The diameter is the caller's intent: the reported radius must be half of
    // it exactly, and the reconstructed mantle must carry that radius.
    for(const double diameter:{24.,16.,10.5}) {
        const double radius=diameter/2;
        const auto expected=drill(stock,30,40,radius);
        const auto result=resizeHoleDiameter(source,wall,diameter);
        require(bool(result),"Resize refused: "+result.message);
        require(result.code==Code::Moved,"Wrong resize code: "+result.message);
        near(result.radius,radius,"Resize radius is not half the requested diameter");
        near(result.height,30,"Resize changed the axial span");
        require(result.axis.IsCoaxial(gp_Ax1(gp_Pnt(30,40,0),gp_Dir(0,0,1)),1.e-8,1.e-6),"Resize moved the hole axis");
        certified(result.shape,240000-30*pi*radius*radius);
        resizeOccupancy(result.shape,{.cx = 30,.cy = 40,.radius = radius});
        require(BRepReconstruction::equivalent(result.shape,expected),"Resize changed unrelated material");
        require(cylindersAt(result.shape,radius)>0,"Resized mantle vanished from the result");
        require(serialized(source)==stamp,"Resize mutated the source B-Rep");
        // A reconstructed mantle stays editable: no history is remembered.
        const auto again=resizeHoleDiameter(result.shape,mantle(result.shape),18.);
        require(bool(again)&&BRepReconstruction::equivalent(again.shape,drill(stock,30,40,9.)),"Repeated resize failed: "+again.message);
    }
    // Requesting the current diameter is an explicit no-op, not a rebuild.
    const auto same=resizeHoleDiameter(source,wall,20.);
    require(bool(same)&&same.code==Code::Unchanged,"Same-diameter resize was not reported unchanged");
    require(BRepReconstruction::equivalent(same.shape,source),"Same-diameter resize changed material");
    // A transformed solid carries the same hole: both a placement-only location
    // and a baked transform must behave like the untransformed fixture.
    gp_Trsf transform;transform.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.71);
    transform.SetTranslationPart(gp_Vec(210,-130,73));
    for(const bool located:{false,true}) {
        auto placed=fixture();
        if(located) placed.Location(TopLoc_Location(transform));
        else placed=BRepBuilderAPI_Transform(placed,transform,true).Shape();
        const auto before=serialized(placed);
        const auto result=resizeHoleDiameter(placed,wallAt(placed,10.),24.);
        require(bool(result),"Transformed resize refused: "+result.message);
        auto expected=drill(stock,30,40,12.);
        if(located) expected.Location(TopLoc_Location(transform));
        else expected=BRepBuilderAPI_Transform(expected,transform,true).Shape();
        require(BRepReconstruction::equivalent(result.shape,expected),"Transformed resize changed material");
        certified(result.shape,240000-4320*pi);
        resizeOccupancy(result.shape,{.cx = 30,.cy = 40,.radius = 12.},transform);
        require(result.axis.IsCoaxial(gp_Ax1(gp_Pnt(30,40,0).Transformed(transform),gp_Dir(0,0,1).Transformed(transform)),1.e-8,1.e-6),"Transformed resize changed the axis");
        require(serialized(placed)==before,"Transformed resize mutated the source");
    }
    // A mantle split around its circumference or along a generator is one
    // wall: the certificate assembles the patch and both exterior rims.
    for(const bool axial:{true,false}) {
        const auto shape=splitMantle(axial);const auto before=serialized(shape);
        const auto result=resizeHoleDiameter(shape,mantle(shape),24.);
        require(bool(result),"Split mantle resize refused: "+result.message);
        require(BRepReconstruction::equivalent(result.shape,drill(stock,30,40,12.)),"Split mantle resize changed material");
        certified(result.shape,240000-4320*pi);
        resizeOccupancy(result.shape,{.cx = 30,.cy = 40,.radius = 12.});
        require(serialized(shape)==before,"Split mantle resize mutated the source");
    }
    // Two touching boxes drilled across the joint: both rim supports are split
    // into coplanar faces, which the rim certificate merges into one plane.
    const auto joined=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(
        BRepPrimAPI_MakeBox(30,80,30).Shape(),BRepPrimAPI_MakeBox(gp_Pnt(30,0,0),70,80,30).Shape());
    const auto divided=drill(joined,30,40,10.);
    require(BRepReconstruction::equivalent(divided,source),"Split rim fixture changed material");
    const auto dividedStamp=serialized(divided);
    const auto splitRim=resizeHoleDiameter(divided,wallAt(divided,10.),24.);
    require(bool(splitRim),"Split coplanar rim resize refused: "+splitRim.message);
    require(BRepReconstruction::equivalent(splitRim.shape,drill(joined,30,40,12.)),"Split coplanar rim resize changed material");
    certified(splitRim.shape,240000-4320*pi);
    require(serialized(divided)==dividedStamp,"Split rim resize mutated the source");
    // An unrelated second opening is preserved exactly, not re-cut.
    const auto pair=drill(source,70,40,5.);const auto pairStamp=serialized(pair);
    const auto pairResize=resizeHoleDiameter(pair,wallAt(pair,10.),24.);
    require(bool(pairResize),"Independent-hole resize refused: "+pairResize.message);
    require(BRepReconstruction::equivalent(pairResize.shape,drill(drill(stock,30,40,12.),70,40,5.)),"Resize changed the independent second hole");
    certified(pairResize.shape,240000-4320*pi-750*pi);
    require(cylindersAt(pairResize.shape,5.)>0,"Independent second opening lost its wall");
    require(serialized(pair)==pairStamp,"Independent-hole resize mutated the source");
    // Performance contract. One resize pays exactly one neighborhood isolation
    // and one local-edit commit, and no adaptive volume integration at all:
    // every volume here is measured analytically. The oblique recognition
    // baseline pays six adaptive integrations, so a resize must not repeat it.
    const bool profiling=BRepTiming::enabled;
    BRepTiming::enabled=true; BRepTiming::detailed=true; BRepTiming::reset();
    { const auto timed=resizeHoleDiameter(source,wall,24.); require(bool(timed),"Timed resize refused: "+timed.message); }
    require(BRepTiming::stats.count("BRepReconstruction.BRepReconstruction::neighborhood")==1
            &&BRepTiming::stats.at("BRepReconstruction.BRepReconstruction::neighborhood").calls==1,
            "Resize repeated the neighborhood isolation");
    require(BRepTiming::stats.count("BRepReconstruction.BRepReconstruction::finishLocal")==1
            &&BRepTiming::stats.at("BRepReconstruction.BRepReconstruction::finishLocal").calls==1,
            "Resize committed more than one local edit");
    require(!BRepTiming::stats.count("Measurement.adaptive"),"Resize paid an adaptive volume integration");
    require(BRepTiming::stats.count("Measurement.analytic")==1,"Resize measured no analytic volume");
    BRepTiming::enabled=profiling; BRepTiming::detailed=false;
    // Named refusals outside the certified through-hole scope. Each returns a
    // null shape, its own diagnostic and an untouched source.
    const auto boss=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,30),gp_Dir(0,0,1)),10.,20.).Shape());
    rimRefused(resizeHoleDiameter(boss,wallAt(boss,10.),24.),Status::Unsupported,Code::UnsupportedFeature,
        "The selected wall faces outward: it is a boss, not a through-hole.","outward boss");
    const auto notch=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,40,-5),gp_Dir(0,0,1)),10.,40.).Shape());
    rimRefused(resizeHoleDiameter(notch,mantle(notch),24.),Status::Unsupported,Code::UnsupportedFeature,
        "The cylindrical void opens through a lateral surface: it is a notch, not a through-hole.","lateral notch");
    for(const auto& fixtureLeg:std::array<std::tuple<std::string,TopoDS_Shape,double,std::string>,3>{
        std::make_tuple("blind floor",BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,10),gp_Dir(0,0,1)),10.,25.).Shape()),24.,
            "Current rim supports do not bound the cylindrical void in both axial directions."),
        std::make_tuple("counterbore",BooleanGeometry::combine<BRepAlgoAPI_Cut>(source,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,15),gp_Dir(0,0,1)),14.,20.).Shape()),32.,
            "The requested diameter crosses a coaxial cylindrical wall of the same feature: a counterbore or stacked segment is resized one certified segment at a time."),
        std::make_tuple("crossing void",drill(drill(stock,30,40,10.),42,40,8.),24.,
            "Cylindrical hole reconstruction needs planar rim supports; a curved intersection needs another material certificate.")}) {
        const auto& shape=std::get<1>(fixtureLeg);const auto before=serialized(shape);
        rimRefused(resizeHoleDiameter(shape,wallAt(shape,10.),std::get<2>(fixtureLeg)),
            Status::Unsupported,Code::UnsupportedFeature,std::get<3>(fixtureLeg),
            std::get<0>(fixtureLeg).c_str());
        require(serialized(shape)==before,"Refusal mutated the source: "+std::get<0>(fixtureLeg));
    }
    // A counterbore is a stack of certified cylindrical segments: the approved
    // recognition milestone certifies the narrow lower wall, so that segment
    // resizes on its own and the shoulder is preserved exactly. Occupancy is
    // checked pointwise because the two segments have different radii.
    const auto stacked=BooleanGeometry::combine<BRepAlgoAPI_Cut>(source,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,15),gp_Dir(0,0,1)),14.,20.).Shape());
    const auto stackedStamp=serialized(stacked);
    const auto segment=resizeHoleDiameter(stacked,wallAt(stacked,10.),24.);
    require(bool(segment),"Counterbore segment resize refused: "+segment.message);
    require(segment.radius==12.,"Counterbore segment resize reported the wrong radius");
    require(BRepReconstruction::equivalent(segment.shape,
        BooleanGeometry::combine<BRepAlgoAPI_Cut>(
            BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
                BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,-5),gp_Dir(0,0,1)),12.,40.).Shape()),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,15),gp_Dir(0,0,1)),14.,20.).Shape())),
        "Counterbore segment resize changed material");
    certified(segment.shape,240000-5100*pi);
    require(cylindersAt(segment.shape,14.)>0,"Counterbore shoulder lost its wall");
    for(const auto& probe:std::array<std::tuple<double,double,double,bool>,6>{
        std::make_tuple(41.,40.,7.,false),std::make_tuple(43.,40.,7.,true),
        std::make_tuple(41.,40.,23.,false),std::make_tuple(43.,40.,23.,false),
        std::make_tuple(45.,40.,23.,true),std::make_tuple(45.,40.,7.,true)}) {
        BRepClass3d_SolidClassifier c(segment.shape,gp_Pnt(std::get<0>(probe),std::get<1>(probe),std::get<2>(probe)),1.e-7);
        require(c.State()==(std::get<3>(probe)?TopAbs_IN:TopAbs_OUT),"Counterbore occupancy mismatch");
    }
    require(serialized(stacked)==stackedStamp,"Counterbore segment resize mutated the source");
    // Invalid diameter input is refused before any geometry is analyzed.
    for(const double bad:{0.,.01,-20.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),4.e7}) {
        const auto rejected=resizeHoleDiameter(source,wall,bad);
        require(!rejected&&rejected.shape.IsNull(),"Invalid diameter was accepted");
        require(rejected.status==Status::InvalidInput&&rejected.code==Code::InvalidDisplacement,"Wrong invalid-input category");
        require(!rejected.message.empty(),"Empty invalid-input diagnostic");
    }
    require(serialized(source)==stamp,"Invalid input mutated the source");
    const auto nothing=resizeHoleDiameter(source,{},24.);
    rimRefused(nothing,Status::InvalidInput,Code::InvalidSource,"Select a face on a solid.","null selection");
    const auto plane=planeAt(source,30);
    require(!resizeHoleDiameter(source,plane,24.),"A planar face was accepted as a hole wall");
    std::cout<<"Exact-diameter hole resize geometry passed\n";
}

// Phase 6C: Move Hole. The displacement is a complete world-space 3D vector,
// exactly as a geometric direction reference or a Point-to-Point B - A supplies
// it. Expectations stay independent of the implementation: the same material
// rebuilt with a plain Boolean cut at the shifted plan centre, BRepClass3d
// membership on a fixed grid, and the analytic volume of that expected solid.
void holeMoveTests() {
    const auto stock=block();
    const auto drill=[](const TopoDS_Shape& part,double cx,double cy,double radius) {
        return BooleanGeometry::combine<BRepAlgoAPI_Cut>(part,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(cx,cy,-5),gp_Dir(0,0,1)),radius,40).Shape());
    };
    const auto source=fixture();const auto wall=mantle(source);const auto stamp=serialized(source);
    struct Leg { double dx, dy, dz; Code code; };
    // Mixed lateral and axial components move the axis line only; a pure axial
    // component leaves the infinite cylinder invariant and is reported unchanged
    // so the caller can skip an Undo entry.
    for(const auto& leg:std::array<Leg,6>{
        Leg{12.5,-7.25,4.5,Code::Moved},
        Leg{-9.5,3.25,-11.75,Code::Moved},
        Leg{6.5,0.,0.,Code::Moved},
        Leg{0.,0.,17.3,Code::Unchanged},
        Leg{0.,0.,-4.25,Code::Unchanged},
        Leg{0.,0.,0.,Code::Unchanged}}) {
        const auto before=serialized(source);
        const auto result=moveHole(source,wall,gp_Vec(leg.dx,leg.dy,leg.dz));
        require(bool(result),"Move Hole refused: "+result.message);
        require(result.code==leg.code,"Wrong Move Hole code: "+result.message);
        near(result.radius,10,"Move Hole changed the hole diameter");
        near(result.height,30,"Move Hole changed the axial span");
        const auto expected=drill(stock,30+leg.dx,40+leg.dy,10.);
        require(BRepReconstruction::equivalent(result.shape,expected),"Move Hole changed material");
        certified(result.shape,240000-3000*pi);
        resizeOccupancy(result.shape,{.cx = 30+leg.dx,.cy = 40+leg.dy,.radius = 10.});
        require(result.axis.IsCoaxial(gp_Ax1(gp_Pnt(30+leg.dx,40+leg.dy,0),gp_Dir(0,0,1)),1.e-8,1.e-6),"Move Hole changed the axis line");
        require(result.axis.Direction().IsEqual(gp_Dir(0,0,1),1.e-8),"Move Hole reversed the axis orientation");
        require(cylindersAt(result.shape,10.)>0,"Moved mantle vanished from the result");
        require(serialized(source)==before,"Move Hole mutated the source B-Rep");
    }
    // The axial component is inert for a through-hole, and the lateral path
    // still agrees with Move Face exactly: no behaviour was forked.
    const auto mixed=moveHole(source,wall,gp_Vec(12.5,-7.25,4.5));
    const auto withoutAxial=moveHole(source,wall,gp_Vec(12.5,-7.25,0.));
    const auto moveFace=moveThroughHole(source,wall,gp_Vec(12.5,-7.25,0.));
    require(bool(mixed)&&bool(withoutAxial)&&bool(moveFace),"Axial invariance leg refused");
    require(mixed.code==Code::Moved&&withoutAxial.code==Code::Moved&&moveFace.code==Code::Moved,"Axial invariance legs reported the wrong code");
    require(BRepReconstruction::equivalent(mixed.shape,withoutAxial.shape),"An axial component changed the material");
    require(BRepReconstruction::equivalent(mixed.shape,moveFace.shape),"Move Hole diverged from Move Face for a lateral vector");
    require(serialized(source)==stamp,"Move Hole mutated the source B-Rep");
    gp_Trsf transform;transform.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.71);
    transform.SetTranslationPart(gp_Vec(210,-130,73));
    // A transformed solid carries the same hole: the displacement is given in
    // the caller's world frame for both a placement-only location and a baked
    // transform, and the result must match the transformed plain Boolean.
    for(const bool located:{false,true}) {
        auto placed=fixture();
        if(located) placed.Location(TopLoc_Location(transform));
        else placed=BRepBuilderAPI_Transform(placed,transform,true).Shape();
        const auto before=serialized(placed);
        const auto result=moveHole(placed,wallAt(placed,10.),gp_Vec(12.5,-7.25,4.5).Transformed(transform));
        require(bool(result),"Transformed Move Hole refused: "+result.message);
        require(result.code==Code::Moved,"Transformed Move Hole reported the wrong code");
        auto expected=drill(stock,42.5,32.75,10.);
        if(located) expected.Location(TopLoc_Location(transform));
        else expected=BRepBuilderAPI_Transform(expected,transform,true).Shape();
        require(BRepReconstruction::equivalent(result.shape,expected),"Transformed Move Hole changed material");
        certified(result.shape,240000-3000*pi);
        resizeOccupancy(result.shape,{.cx = 42.5,.cy = 32.75,.radius = 10.},transform);
        require(result.axis.IsCoaxial(gp_Ax1(gp_Pnt(42.5,32.75,0).Transformed(transform),gp_Dir(0,0,1).Transformed(transform)),1.e-8,1.e-6),"Transformed Move Hole changed the axis line");
        require(serialized(placed)==before,"Transformed Move Hole mutated the source");
    }
    // A mantle split along a generator or around its circumference is still one
    // wall, and coplanar rim supports split across a fused joint are one plane.
    for(const bool axial:{true,false}) {
        const auto shape=splitMantle(axial);const auto before=serialized(shape);
        const auto result=moveHole(shape,mantle(shape),gp_Vec(12.5,-7.25,4.5));
        require(bool(result),"Split mantle Move Hole refused: "+result.message);
        require(BRepReconstruction::equivalent(result.shape,drill(stock,42.5,32.75,10.)),"Split mantle Move Hole changed material");
        certified(result.shape,240000-3000*pi);
        resizeOccupancy(result.shape,{.cx = 42.5,.cy = 32.75,.radius = 10.});
        require(serialized(shape)==before,"Split mantle Move Hole mutated the source");
    }
    const auto joined=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(
        BRepPrimAPI_MakeBox(30,80,30).Shape(),BRepPrimAPI_MakeBox(gp_Pnt(30,0,0),70,80,30).Shape());
    const auto divided=drill(joined,30,40,10.);
    require(BRepReconstruction::equivalent(divided,source),"Split rim fixture changed material");
    const auto dividedStamp=serialized(divided);
    const auto splitRim=moveHole(divided,wallAt(divided,10.),gp_Vec(12.5,-7.25,4.5));
    require(bool(splitRim),"Split coplanar rim Move Hole refused: "+splitRim.message);
    require(BRepReconstruction::equivalent(splitRim.shape,drill(joined,42.5,32.75,10.)),"Split coplanar rim Move Hole changed material");
    certified(splitRim.shape,240000-3000*pi);
    require(serialized(divided)==dividedStamp,"Split rim Move Hole mutated the source");
    // An unrelated second opening is preserved exactly, not re-cut.
    const auto pair=drill(source,70,40,5.);const auto pairStamp=serialized(pair);
    const auto pairMove=moveHole(pair,wallAt(pair,10.),gp_Vec(8.,-3.,6.));
    require(bool(pairMove),"Independent-hole Move Hole refused: "+pairMove.message);
    require(BRepReconstruction::equivalent(pairMove.shape,drill(drill(stock,38,37,10.),70,40,5.)),"Move Hole changed the independent second hole");
    certified(pairMove.shape,240000-3750*pi);
    require(cylindersAt(pairMove.shape,5.)>0,"Independent second opening lost its wall");
    require(serialized(pair)==pairStamp,"Independent-hole Move Hole mutated the source");
    // An oblique opening: elliptical rims on both planes. The destination is
    // re-intersected with those same planes, so the real intersection curves
    // are reconstructed and no historical end cap is invented.
    const gp_Dir tilted(1,0,4);
    const auto oblique=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,-10),tilted),7,60).Shape());
    const auto obliqueStamp=serialized(oblique);
    const auto obliqueMove=moveHole(oblique,mantle(oblique),gp_Vec(6.,4.,0.)+gp_Vec(tilted)*9.);
    require(bool(obliqueMove),"Oblique Move Hole refused: "+obliqueMove.message);
    require(obliqueMove.code==Code::Moved,"Oblique Move Hole reported the wrong code");
    const auto obliqueExpected=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(36,44,-10),tilted),7,60).Shape());
    require(BRepReconstruction::equivalent(obliqueMove.shape,obliqueExpected),"Oblique Move Hole changed material");
    certified(obliqueMove.shape,240000-49*pi*30/tilted.Z());
    near(obliqueMove.radius,7,"Oblique Move Hole changed the radius");
    // The reported span is the axial extent of the rim-bounded void, so an
    // oblique opening measures the centreline depth plus the ellipse amplitude
    // at each rim; for a perpendicular rim that amplitude is zero.
    const double obliqueDot=tilted.Z();
    near(obliqueMove.height,30/obliqueDot+2*(7*std::sqrt(1-obliqueDot*obliqueDot)/obliqueDot),"Oblique Move Hole changed the axial span");
    require(obliqueMove.axis.IsCoaxial(gp_Ax1(gp_Pnt(36,44,-10),tilted),1.e-8,1.e-6),"Oblique Move Hole changed the axis line");
    require(serialized(oblique)==obliqueStamp,"Oblique Move Hole mutated the source");
    // Near the boundary: the rim circle stays inside the stock but only 2 mm
    // clear of a side face, so the reconstruction must not lean on a margin.
    const auto nearWall=moveHole(source,wall,gp_Vec(58.,0.,3.));
    require(bool(nearWall),"Near-boundary Move Hole refused: "+nearWall.message);
    require(nearWall.code==Code::Moved,"Near-boundary Move Hole reported the wrong code");
    require(BRepReconstruction::equivalent(nearWall.shape,drill(stock,88,40,10.)),"Near-boundary Move Hole changed material");
    certified(nearWall.shape,240000-3000*pi);
    resizeOccupancy(nearWall.shape,{.cx = 88,.cy = 40,.radius = 10.});
    require(serialized(source)==stamp,"Near-boundary Move Hole mutated the source B-Rep");
    // Performance contract. One move pays exactly one neighborhood isolation
    // and one local-edit commit, and no adaptive volume integration: the
    // oblique recognition baseline pays six, so a move must not repeat it.
    const bool profiling=BRepTiming::enabled;
    BRepTiming::enabled=true; BRepTiming::detailed=true; BRepTiming::reset();
    { const auto timed=moveHole(source,wall,gp_Vec(12.5,-7.25,4.5)); require(bool(timed),"Timed Move Hole refused: "+timed.message); }
    require(BRepTiming::stats.count("BRepReconstruction.BRepReconstruction::neighborhood")==1
            &&BRepTiming::stats.at("BRepReconstruction.BRepReconstruction::neighborhood").calls==1,
            "Move Hole repeated the neighborhood isolation");
    require(BRepTiming::stats.count("BRepReconstruction.BRepReconstruction::finishLocal")==1
            &&BRepTiming::stats.at("BRepReconstruction.BRepReconstruction::finishLocal").calls==1,
            "Move Hole committed more than one local edit");
    require(!BRepTiming::stats.count("Measurement.adaptive"),"Move Hole paid an adaptive volume integration");
    require(BRepTiming::stats.count("Measurement.analytic")==1,"Move Hole measured no analytic volume");
    BRepTiming::enabled=profiling; BRepTiming::detailed=false;
    // Named refusals outside the certified through-hole scope: a null shape,
    // its own diagnostic and an untouched source.
    const auto boss=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,30),gp_Dir(0,0,1)),10.,20.).Shape());
    rimRefused(moveHole(boss,wallAt(boss,10.),gp_Vec(5.,0.,2.)),Status::Unsupported,Code::UnsupportedFeature,
        "The selected wall faces outward: it is a boss, not a through-hole.","outward boss");
    const auto notch=BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,40,-5),gp_Dir(0,0,1)),10.,40.).Shape());
    rimRefused(moveHole(notch,mantle(notch),gp_Vec(0.,5.,3.)),Status::Unsupported,Code::UnsupportedFeature,
        "The cylindrical void opens through a lateral surface: it is a notch, not a through-hole.","lateral notch");
    for(const auto& leg:std::array<std::tuple<std::string,TopoDS_Shape,gp_Vec,std::string>,3>{
        std::make_tuple("blind floor",BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,10),gp_Dir(0,0,1)),10.,25.).Shape()),gp_Vec(5.,0.,4.),
            "Current rim supports do not bound the cylindrical void in both axial directions."),
        std::make_tuple("crossing void",drill(drill(stock,30,40,10.),42,40,8.),gp_Vec(5.,0.,0.),
            "Cylindrical hole reconstruction needs planar rim supports; a curved intersection needs another material certificate."),
        std::make_tuple("counterbore segment",BooleanGeometry::combine<BRepAlgoAPI_Cut>(source,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,15),gp_Dir(0,0,1)),14.,20.).Shape()),gp_Vec(5.,0.,0.),
            "Requested hole would end inside material beyond its current rim supports.")}) {
        const auto& shape=std::get<1>(leg);const auto before=serialized(shape);
        rimRefused(moveHole(shape,wallAt(shape,10.),std::get<2>(leg)),
            Status::Unsupported,Code::UnsupportedFeature,std::get<3>(leg),
            std::get<0>(leg).c_str());
        require(serialized(shape)==before,"Refusal mutated the source: "+std::get<0>(leg));
    }
    // Invalid input is refused before any geometry is analyzed.
    for(const auto& bad:std::array<gp_Vec,3>{
        gp_Vec(std::numeric_limits<double>::quiet_NaN(),0,0),
        gp_Vec(0,std::numeric_limits<double>::infinity(),0),
        gp_Vec(0,0,-std::numeric_limits<double>::infinity())}) {
        const auto rejected=moveHole(source,wall,bad);
        require(!rejected&&rejected.shape.IsNull(),"Invalid displacement was accepted");
        require(rejected.status==Status::InvalidInput&&rejected.code==Code::InvalidDisplacement,"Wrong invalid-input category");
        require(!rejected.message.empty(),"Empty invalid-input diagnostic");
    }
    require(serialized(source)==stamp,"Invalid input mutated the source");
    rimRefused(moveHole(source,{},gp_Vec(5.,0.,0.)),Status::InvalidInput,Code::InvalidSource,"Select a face on a solid.","null selection");
    rimRefused(moveHole(source,planeAt(source,30),gp_Vec(5.,0.,0.)),Status::Unsupported,Code::UnsupportedFeature,
        "Selected cylindrical wall has no certified through-hole move path.","planar selection");
    std::cout<<"Cylindrical hole move geometry passed\n";
}

void splitSupportTests() {
    using CylindricalHoleRecognition::Kind;
    using CylindricalHoleRecognition::recognize;
    // Keep the joint between two touching boxes. Drilling across it splits
    // both support faces and the rim edges, without any artificial gap.
    const auto stock = BooleanGeometry::combine<BRepAlgoAPI_Fuse>(
        BRepPrimAPI_MakeBox(30,80,30).Shape(), BRepPrimAPI_MakeBox(gp_Pnt(30,0,0),70,80,30).Shape());
    auto drill = [](const TopoDS_Shape& part, double x, double radius) {
        return BooleanGeometry::combine<BRepAlgoAPI_Cut>(part,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,40,-5),gp_Dir(0,0,1)),radius,40).Shape());
    };
    const auto divided = drill(stock,30,10);
    require(BRepReconstruction::equivalent(divided,fixture()), "Split fixture changed material");
    const auto two = drill(divided,75,7);
    gp_Trsf transform;
    transform.SetRotation(gp_Ax1(gp_Pnt(),gp_Dir(1,2,3)),.71);
    transform.SetTranslationPart(gp_Vec(75,-25,19));
    auto verify = [](const TopoDS_Shape& shape, const gp_Trsf& placement, int expected) {
        const auto before = serialized(shape);
        int checked = 0;
        for (TopExp_Explorer it(shape,TopAbs_FACE); it.More(); it.Next()) {
            const auto face = TopoDS::Face(it.Current());
            const BRepAdaptor_Surface surface(face);
            if (surface.GetType() != GeomAbs_Cylinder) continue;
            if (BRepTiming::enabled) BRepTiming::reset();
            const auto result = measuredRecognition(shape,face);
            reportVolumes(expected == 1 ? "split supports" : "placed pair");
            require(result.kind == Kind::ThroughHole && result.hole, "Split rim refused: " + result.message);
            const auto& hole = *result.hole;
            const bool split = surface.Cylinder().Radius() > 8;
            near(hole.radius, split ? 10 : 7, "Wrong selected radius");
            near(hole.depth, 30, "Split rim changed depth");
            near(hole.axis.Location().Distance(gp_Pnt(split ? 30 : 75,40,0).Transformed(placement)),
                 0, "Wrong selected center");
            for (const auto& opening : hole.openings) {
                require(opening.supports.size() == (split ? 2U : 1U), "Wrong supporting face count");
                require(BRep_Tool::IsClosed(opening.loop), "Rim loop is open");
                TopTools_IndexedMapOfShape rim, walls;
                TopExp::MapShapes(opening.loop,TopAbs_EDGE,rim);
                for (const auto& wall : hole.walls) TopExp::MapShapes(wall,TopAbs_EDGE,walls);
                require(rim.Extent() >= (split ? 2 : 1), "Incomplete rim");
                for (int i = 1; i <= rim.Extent(); ++i)
                    require(walls.Contains(rim(i)), "Rim contains a seam or unrelated edge");
            }
            ++checked;
        }
        require(checked == expected && before == serialized(shape), "Missing wall or source mutation");
    };
    verify(divided, gp_Trsf(), 1);
    verify(two.Moved(TopLoc_Location(transform)), transform, 2);
    // Only the upper rim is split. Keep the lower support's original wire.
    const auto plain = fixture();
    const auto top = planeAt(plain,30);
    BRepFeat_SplitShape split(plain);
    split.Add(BRepBuilderAPI_MakeEdge(gp_Pnt(30,0,30),gp_Pnt(30,30,30)).Edge(),top);
    split.Add(BRepBuilderAPI_MakeEdge(gp_Pnt(30,50,30),gp_Pnt(30,80,30)).Edge(),top);
    split.Build();
    require(split.IsDone(), "Could not split just the upper support");
    const auto upper = split.Shape();
    const auto stamp = serialized(upper);
    const auto one = recognize(upper,mantle(upper));
    require(one.kind == Kind::ThroughHole && one.hole &&
            one.hole->openings[0].supports.size() == 1 && one.hole->openings[1].supports.size() == 2,
            "One-sided rim split failed: " + one.message);
    require(stamp == serialized(upper), "One-sided split recognition mutated input");

    const auto stepped = drill(BooleanGeometry::combine<BRepAlgoAPI_Fuse>(
        BRepPrimAPI_MakeBox(30,80,30).Shape(), BRepPrimAPI_MakeBox(gp_Pnt(30,0,0),70,80,29).Shape()),30,10);
    const auto steppedBefore = serialized(stepped);
    const auto step = recognize(stepped,mantle(stepped));
    require(step.kind == Kind::Ambiguous && !step.hole && steppedBefore == serialized(stepped),
            "Noncoplanar rim was merged or modified");

    const auto crossing = drill(divided,42,8);
    const auto before = serialized(crossing);
    int refused = 0;
    for (TopExp_Explorer it(crossing,TopAbs_FACE); it.More(); it.Next()) {
        const auto face = TopoDS::Face(it.Current());
        if (BRepAdaptor_Surface(face).GetType() != GeomAbs_Cylinder) continue;
        const auto result = recognize(crossing,face);
        require(result.kind == Kind::Ambiguous && !result.hole, "Interacting split rims accepted");
        ++refused;
    }
    require(refused >= 2 && before == serialized(crossing), "Intersection fixture or refusal mutation");
}

// Each recognition must admit its own source and void. Only those two
// automatic measurements may supply the right operands of the two proofs.
void checkVolumeTrace() {
    std::vector<std::pair<int, double>> references, reused;
    int cutsAndCommons = 0;
    for (const auto& event : BRepTiming::details) {
        if (!event.path.starts_with("Hole.recognize#") || event.path.find("::normalize#") != std::string::npos) continue;
        if (event.kind == "Measure.Volume") {
            require(event.mode == 0 || event.mode == 1, "Unexpected volume integration policy");
            if (event.path.find("BRepCertification.singleSolid#") != std::string::npos)
                references.emplace_back(event.a, event.value);
            if (event.path.find("BRepCertification.equivalent#") != std::string::npos) ++cutsAndCommons;
        }
        if (event.kind == "Reuse.Volume") reused.emplace_back(event.a, event.value);
    }
    require(references.size() == 2 && references[0].first != references[1].first,
            "Expected fresh source and void measurements");
    require(reused.size() == 2 && reused[0] == references[1] && reused[1] == references[0],
            "Reused a different volume or shape");
    require(cutsAndCommons == 4 && BRepTiming::stats.at("OCCT.materialCommon.Build").calls >= 2,
            "Cut or material Common measurement was skipped");
}

void volumeScopeTests() {
    using CylindricalHoleRecognition::recognize;
    BRepTiming::enabled = BRepTiming::detailed = true;
    const auto check = [](const TopoDS_Shape& part, double radius, const gp_Pnt& start) {
        const auto before = serialized(part);
        BRepTiming::reset();
        const auto result = measuredRecognition(part, mantle(part));
        require(result.hole.has_value(), "Expected an independently certified hole: " + result.message);
        checkVolumeTrace();
        near(result.hole->radius, radius, "Stale radius");
        near(result.hole->axis.Location().Distance(start), 0, "Stale location");
        require(before == serialized(part), "Volume verification mutated source");
        return result.hole->walls.front();
    };
    const auto original = fixture();
    const auto shell = TopExp_Explorer(original, TopAbs_SHELL).Current();
    BRep_Builder builder;
    TopoDS_Solid body;
    builder.MakeSolid(body);
    builder.Add(body, shell);
    const gp_Pnt center(30,40,0);
    const auto wall = check(body, 10, center);
    require(!wall.IsPartner(check(body, 10, center)), "Independent evaluations shared a wall");
    gp_Trsf transform;
    transform.SetRotation(gp_Ax1(gp_Pnt(), gp_Dir(1,2,3)), .71);
    transform.SetTranslationPart(gp_Vec(75,-25,19));
    const auto placed = body.Moved(TopLoc_Location(transform));
    require(placed.IsPartner(body) && !placed.IsSame(body), "Expected changed location only");
    check(placed, 10, center.Transformed(transform));

    const auto reversed = body.Reversed();
    require(reversed.IsSame(body) && !reversed.IsEqual(body), "Expected changed orientation only");
    BRepTiming::reset();
    const auto refused = recognize(reversed, mantle(reversed));
    require(!refused.hole && !BRepTiming::stats.contains("BRepCertification.rimVolumeReused"),
            "Reversed material inherited a positive certificate");

    // Deliberately replace geometry beneath an identical root handle.
    const auto alias = body;
    const auto larger = BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
        BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,-5),gp_Dir(0,0,1)),12,40).Shape());
    builder.Remove(body, shell);
    builder.Add(body, TopExp_Explorer(larger, TopAbs_SHELL).Current());
    require(alias.IsEqual(body), "Expected unchanged TShape, orientation and location");
    check(alias, 12, center);
    check(original, 10, center);

    // Public properties and material comparisons always measure afresh.
    // Even an equal-volume relocation cannot satisfy the Common proof.
    BRepTiming::reset();
    const auto cap = planeAt(original, 30);
    BRepMeasurement::Result automatic, adaptive;
    QString error;
    require(BRepMeasurement::area(cap, automatic, error) && !automatic.adaptive &&
            BRepMeasurement::area(cap, adaptive, error, BRepMeasurement::Integration::Adaptive) &&
            adaptive.adaptive && adaptive.relativeError <= 1.e-12, "Area policy was not honored");
    near(automatic.properties.Mass(), adaptive.properties.Mass(), "Area policies disagree");
    require(!BRepReconstruction::equivalent(original, placed) &&
            BRepReconstruction::equivalent(body, larger) &&
            !BRepTiming::stats.contains("BRepCertification.rimVolumeReused"),
            "Recognition volume escaped to public material comparisons");
    const auto moved = moveThroughHole(original, mantle(original), gp_Vec(5,0,0));
    require(bool(moved) && !BRepTiming::stats.contains("BRepCertification.rimVolumeReused"),
            "Move Face entered the recognition-only handoff");
    check(moved.shape, 10, gp_Pnt(35,40,0));
}

void recognitionTests() {
    using CylindricalHoleRecognition::Kind;
    using CylindricalHoleRecognition::recognize;
    auto check = [](const char* name, Kind expected, auto build) {
        if (BRepTiming::enabled) BRepTiming::reset();
        const auto shape = [&] {
            BRepTiming::Scope timing("Hole.fixture");
            return build();
        }();
        const auto before = serialized(shape);
        auto result = measuredRecognition(shape, mantle(shape));
        require(result.kind == expected, std::string(name) + " unexpected classification: " + result.message);
        require(result.hole.has_value() == (expected == Kind::ThroughHole), "Incorrect certificate presence");
        require(before == serialized(shape), "Recognition changed source geometry");
        if (BRepTiming::detailed && result.hole) checkVolumeTrace();
        reportVolumes(name);
        return result;
    };
    TopoDS_Shape source;
    gp_Trsf transform;
    transform.SetRotation(gp_Ax1(gp_Pnt(), gp_Dir(1,2,3)), .71);
    transform.SetTranslationPart(gp_Vec(75,-25,19));
    const auto result = check("placed hole", Kind::ThroughHole, [&] {
        source = fixture();
        return source.Moved(TopLoc_Location(transform));
    });
    if (!result.hole) throw std::runtime_error(result.message);
    const auto& hole = *result.hole;
    near(hole.radius, 10, "Wrong hole radius");
    near(hole.depth, 30, "Wrong hole depth");
    near(hole.axis.Location().Distance(gp_Pnt(30,40,0).Transformed(transform)), 0, "Wrong start");
    require(hole.axis.Direction().IsEqual(gp_Dir(0,0,1).Transformed(transform), 1.e-8), "Wrong axis");
    require(!hole.openings[0].support.IsSame(hole.openings[1].support) &&
            !hole.openings[0].loop.IsNull() && !hole.openings[1].loop.IsNull(), "Missing opening topology");
    for (bool axial : {true,false}) {
        const auto split = check(axial ? "axial" : "angular", Kind::ThroughHole,
                                 [&] { return splitMantle(axial); });
        require(split.hole && split.hole->walls.size() == 2, "Incomplete wall patch");
    }
    // Equivalent perforated profile extruded downwards, with no Boolean cut.
    const auto extruded = check("extruded profile", Kind::ThroughHole, [&] {
        const gp_Circ circle(gp_Ax2(gp_Pnt(30,40,30), gp_Dir(0,0,1)), 10);
        auto inner = BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(circle).Edge()).Wire();
        inner.Reverse();
        const auto profile = BRepBuilderAPI_MakeFace(planeAt(block(),30), inner).Face();
        const auto prism = BRepPrimAPI_MakePrism(profile, gp_Vec(0,0,-30)).Shape();
        require(BRepReconstruction::equivalent(prism, source), "Profile fixture differs from drilled stock");
        return prism;
    });
    if (!extruded.hole) throw std::runtime_error(extruded.message);
    near(extruded.hole->depth, hole.depth, "Extrusion changed depth");
    near(extruded.hole->radius, hole.radius, "Extrusion changed radius");

    const gp_Dir tilted(1,0,4);
    const bool profiling = BRepTiming::enabled;
    BRepTiming::enabled = true;
    const auto oblique = check("elliptical rims", Kind::ThroughHole, [&] {
        return BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,-10), tilted), 7, 60).Shape());
    });
    require(BRepTiming::stats.at("Measurement.adaptive").calls == 6 &&
            BRepTiming::stats.at("BRepCertification.rimVolumeReused").calls == 2,
            "Unexpected oblique integration or reuse count");
    BRepTiming::enabled = profiling;
    if (!oblique.hole) throw std::runtime_error(oblique.message);
    near(oblique.hole->depth,
         30 / tilted.Z(), "Oblique depth must measure along the centerline");
    auto drill = [](const TopoDS_Shape& stock, double x, double z, double radius) {
        return BooleanGeometry::combine<BRepAlgoAPI_Cut>(stock,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,40,z),gp_Dir(0,0,1)),radius,45).Shape());
    };
    check("independent holes", Kind::ThroughHole, [&] { return drill(source,75,-5,7); });
    check("boss", Kind::Boss, [&] { return bossFixture(); });
    check("notch", Kind::Notch, [&] { return drill(block(),0,-5,10); });
    check("blind", Kind::BlindHole, [&] { return drill(block(),30,10,10); });
    check("intersecting holes", Kind::Ambiguous, [&] { return drill(source,42,-5,10); });
    check("counterbore", Kind::Ambiguous, [&] { return drill(source,30,15,14); });
    require(recognize(source,mantle(fixture())).kind == Kind::InvalidInput, "Accepted foreign wall");
    const auto box = block();
    require(recognize(box,TopoDS::Face(TopExp_Explorer(box,TopAbs_FACE).Current())).kind == Kind::NonCylinder,
            "Accepted planar wall");
}
}
int main(int argc,char** argv) {
    try {
        if (argc > 1 && std::string(argv[1]) == "--volume-scope") {
            volumeScopeTests();
            return 0;
        }
        if (argc > 2 && (std::string(argv[1]) == "--recognition" || std::string(argv[1]) == "--split-supports")) {
            BRepTiming::detailed = std::string(argv[2]) == "--trace";
            BRepTiming::enabled = BRepTiming::detailed || std::string(argv[2]) == "--profile";
        }
        if (argc > 1 && std::string(argv[1]) == "--split-supports") {
            splitSupportTests();
            return 0;
        }
        if (argc > 1 && std::string(argv[1]) == "--recognition") {
            recognitionTests();
            return 0;
        }
        if(argc>1&&std::string(argv[1])=="--pull-gaps") {boundaryPullGapTests();std::cout<<"Boundary Pull gap geometry passed\n";return 0;}
        if(argc>1&&std::string(argv[1])=="--repeated-boss-detail") {repeatedBossDetailTests();std::cout<<"Imported/split boundary boss geometry passed\n";return 0;}
        if(argc>1&&std::string(argv[1])=="--repeated-boss") {repeatedBossTests();std::cout<<"Repeated boundary boss geometry passed\n";return 0;}
        if(argc>1&&std::string(argv[1])=="--notch") {openNotchTests();std::cout<<"Repeated open-notch geometry passed\n";return 0;}
        if(argc>1&&std::string(argv[1])=="--radius") {radialPullTests();std::cout<<"Certified radial Pull geometry passed\n";return 0;}
        if(argc>1&&std::string(argv[1])=="--hole-resize") {holeResizeTests();return 0;}
        if(argc>1&&std::string(argv[1])=="--hole-move") {holeMoveTests();return 0;}
        if(argc>1&&std::string(argv[1])=="--rim-contract") {
            planarRimContractTests();std::cout<<"Planar rim refusal contract geometry passed\n";return 0;
        }
        if(argc>1&&std::string(argv[1])=="--local") {
            localNeighborhoodTests();std::cout<<"Local geometric neighborhood tests passed\n";return 0;
        }
        if(argc>1&&std::string(argv[1])=="--boundary") {
            boundaryFollowUpTests();std::cout<<"Boundary follow-up geometry tests passed\n";return 0;
        }
        if(argc>1&&std::string(argv[1])=="--independent") {
            independentFeatureTests();std::cout<<"Independent cylindrical feature geometry tests passed\n";return 0;
        }
        const double full=240000-3000*pi,half=240000-1500*pi;
        moveCase(25,5,full);moveCase(70,0,half);moveCase(100,0,240000,Code::HoleExited);
        moveCase(80,0,240000,Code::HoleExited); // external tangency, no removed volume
        moveCase(-30,0,half);moveCase(-15,-10,full);moveCase(70,40,240000-750*pi);
        const double segment=100*std::acos(.5)-5*std::sqrt(75.);
        moveCase(75,0,240000-30*segment);moveCase(-35,0,240000-30*segment);
        splitMantleCase(true);splitMantleCase(false);
        moveCase(0,0,full,Code::Unchanged);
        gp_Trsf transform;transform.SetRotation(gp_Ax1(gp_Pnt(0,0,0),gp_Dir(1,2,3)),.71);
        transform.SetTranslationPart(gp_Vec(210,-130,73));
        moveCase(25,5,full,Code::Moved,transform);moveCase(70,0,half,Code::Moved,transform,true);
        moveCase(100,0,240000,Code::HoleExited,transform,true);
        const auto source=fixture();const auto selected=mantle(source);
        const auto downward=BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,35),gp_Dir(0,0,-1)),10,40).Shape());
        const auto downResult=moveThroughHole(downward,mantle(downward),gp_Vec(25,5,0));
        require(bool(downResult),"Downward-axis hole was refused: "+downResult.message);
        certified(downResult.shape,full);occupancy(downResult.shape,55,45);
        refused(source,selected,gp_Vec(3,0,1),Status::InvalidInput);
        refused(source,selected,gp_Vec(std::numeric_limits<double>::quiet_NaN(),0,0),Status::InvalidInput);
        refused(source,selected,gp_Vec(0,std::numeric_limits<double>::infinity(),0),Status::InvalidInput);
        refused(source,mantle(fixture()),gp_Vec(1,0,0),Status::Unsupported);
        refused(source,{},gp_Vec(1,0,0),Status::Unsupported);
        refused(selected,selected,gp_Vec(1,0,0),Status::InvalidInput); // open mantle, no solid
        TopoDS_Face plane;
        for(TopExp_Explorer f(source,TopAbs_FACE);f.More();f.Next())
            if(BRepAdaptor_Surface(TopoDS::Face(f.Current())).GetType()==GeomAbs_Plane) {plane=TopoDS::Face(f.Current());break;}
        refused(source,plane,gp_Vec(1,0,0),Status::Unsupported);
        const auto blind=BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,10),gp_Dir(0,0,1)),10,25).Shape());
        refused(blind,mantle(blind),gp_Vec(5,0,0),Status::Unsupported);
        const auto notch=BooleanGeometry::combine<BRepAlgoAPI_Cut>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(0,40,-5),gp_Dir(0,0,1)),10,40).Shape());
        const auto repeated=moveThroughHole(notch,mantle(notch),gp_Vec(5,0,0));
        require(bool(repeated),"Open source notch was refused: "+repeated.message);occupancy(repeated.shape,5,40);
        certified(repeated.shape,240000-30*(100*(pi/2+std::asin(.5))+5*std::sqrt(75.)));
        const auto cylinder=BRepPrimAPI_MakeCylinder(10,30).Shape();
        refused(cylinder,mantle(cylinder),gp_Vec(5,0,0),Status::Unsupported);
        const auto boss=BooleanGeometry::combine<BRepAlgoAPI_Fuse>(block(),
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30,40,30),gp_Dir(0,0,1)),10,20).Shape());
        refused(boss,mantle(boss),gp_Vec(5,0,0),Status::Unsupported);
        const auto two=BooleanGeometry::combine<BRepAlgoAPI_Cut>(source,
            BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(70,40,-5),gp_Dir(0,0,1)),5,40).Shape());
        const auto movedTwo=moveThroughHole(two,mantle(two),gp_Vec(5,0,0));
        require(bool(movedTwo),"Independent second hole was refused: "+movedTwo.message);certified(movedTwo.shape,240000-3750*pi);
        // A circle crossing both sides can isolate a corner island. A valid
        // multi-solid Boolean is still an invalid Move Face result.
        refused(source,selected,gp_Vec(-22,-32,0),Status::Failure);
        refused(source,selected,gp_Vec(-20,0,0),Status::Failure); // pinched tangent wall
        bossTests();
        std::cout<<"Cylindrical move geometry tests passed\n";return 0;
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
