// tests/ViewportPixelScalingTest.cpp
//
// D2 regression: HiDPI viewport framebuffer size and coordinate conversion.
//
// Root cause (manual acceptance on Fedora KDE at 200% physical scaling, PR #84
// commit 0c7bae2): the OCCT neutral window was declared with the Qt *logical*
// size (width() x height()), while Qt/X11 creates the drawable - and therefore
// the GLX framebuffer - at logical size x devicePixelRatio. OCCT then sets a
// GL viewport of the declared size inside a larger framebuffer, so at 200% the
// model is confined to the lower-left quarter of the widget and every pixel<->
// world mapping is off by the ratio.
//
// The fix makes OCCT's pixel space device pixels and keeps everything the
// application reasons about (Qt events, hit tolerances, snap radii, panel
// placement, drag distances) in logical pixels, through the single adapter
// layer in CadViewport. These legs pin that contract:
//
//   --pixel-scaling-window      OCCT window/view size == logical x ratio
//   --pixel-scaling-conversions pure ratio math for 1.0/1.25/1.5/1.75/2.0
//   --pixel-scaling-projection  model fills and centres in the *logical* viewport
//   --pixel-scaling-picking     hover pick at a projected face centre
//   --pixel-scaling-resize      resize and screen (ratio) changes re-declare it
//   --pixel-scaling-framebuffer opt-in physical on-screen framebuffer check
//
// The first five legs run twice in CI (standard DPI and QT_SCALE_FACTOR=2), so
// a mismatch between the declared window and the drawable fails on the HiDPI
// leg. The framebuffer leg is the only one that reads real screen pixels; it
// self-skips where the platform does not expose them (see its output) and is
// built into CTest only when OPENDESIGNER_ENABLE_HIDPI_FRAMEBUFFER_TEST=ON.

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPixmap>
#include <QScreen>
#include <QSize>
#include <QWindow>

#include <Aspect_NeutralWindow.hxx>
#include <Aspect_Window.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <StdSelect_BRepOwner.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shape.hxx>
#include <V3d_View.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "CadViewport.h"

struct ViewportPixelScalingTest {
    static void require(bool condition,const char* message) {
        if(!condition) throw std::runtime_error(message);
    }
    static void require(bool condition,const std::string& message) {
        if(!condition) throw std::runtime_error(message);
    }

    // The declared OCCT window and the view's own pixel size must both equal
    // the widget's logical size times the device pixel ratio. This is the
    // direct assertion for the D2 defect: at 200% the old code declared
    // 1000x800 for a 2000x1600 drawable.
    static void windowSize() {
        CadViewport v;
        v.resize(1000,800);
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        const qreal ratio = v.devicePixelRatioF();
        require(ratio >= 1.0,"device pixel ratio unavailable");
        const QString scaleFactor = qEnvironmentVariable("QT_SCALE_FACTOR");
        if(!scaleFactor.isEmpty() && scaleFactor.toDouble() > 1.5)
            require(ratio > 1.5,"HiDPI leg did not receive a scaled device pixel ratio");
        require(v.size()==QSize(1000,800),"widget logical size changed under scaling");
        const QSize expected = CadViewport::deviceWindowPixelSize(v.size(),ratio);
        require(expected.width()>=v.size().width()&&expected.height()>=v.size().height(),
                "expected device size smaller than the logical size");
        Standard_Integer width = 0,height = 0;
        v.view_->Window()->Size(width,height);
        require(width==expected.width()&&height==expected.height(),
                "OCCT window is not declared in device pixels: window "
                +std::to_string(width)+"x"+std::to_string(height)+" expected "
                +std::to_string(expected.width())+"x"+std::to_string(expected.height()));
        require(std::abs(v.windowPixelRatio_-ratio)<1e-9,"recorded window ratio out of sync");
        // V3d_View::Size() returns the world-space extent of the view, not pixels,
        // so pixel-space consistency is asserted by the projection leg: FitAll
        // zooms to the declared window, and the model only fills the *logical*
        // viewport when the declared window is the device size.
    }

    // Pure conversion math, independent of a live window: Qt 6.11 has no per-window
    // device pixel ratio setter, so fractional ratios are covered here rather
    // than by spawning one process per ratio.
    static void conversions() {
        for(const qreal ratio:{1.0,1.25,1.5,1.75,2.0}) {
            const QSize logical(1000,800);
            const QSize device = CadViewport::deviceWindowPixelSize(logical,ratio);
            require(device.width()==qRound(logical.width()*ratio)&&
                    device.height()==qRound(logical.height()*ratio),"device window size wrong");
            require(CadViewport::deviceWindowPixelSize(QSize(0,0),ratio)==QSize(1,1),
                    "degenerate window must stay non-zero");
            int previousDevice = -1;
            for(int x=0;x<=logical.width();++x) {
                const QPoint point(x,logical.height()-x);
                const QPoint scaled = CadViewport::toDevicePixelAt(point,ratio);
                const QPointF back = CadViewport::fromDevicePixelAt(scaled,ratio);
                require(std::abs(back.x()-point.x())<=0.5+1e-9&&
                        std::abs(back.y()-point.y())<=0.5+1e-9,"round trip drifts beyond half a pixel");
                require(scaled.x()>previousDevice,"logical->device mapping not injective");
                previousDevice = scaled.x();
            }
            require(CadViewport::deviceToleranceAt(4,ratio)==qMax(1,qRound(4*ratio)),
                    "selection aperture not scaled exactly once");
            require(CadViewport::deviceToleranceAt(0.2,ratio)==1,
                    "sub-pixel aperture must stay at one device pixel");
            require(CadViewport::deviceToleranceAt(4,ratio)/ratio<=4.5+1e-9,
                    "selection aperture grows beyond its logical budget");
            require(CadViewport::deviceToleranceAt(4,ratio)>=4,
                    "selection aperture shrinks below its logical size");
            // A picking aim has to be able to address every device pixel. Qt 6
            // reports the cursor in fractional logical pixels, so walking the
            // device grid back through the fractional logical position must
            // reproduce each coordinate exactly. An aim snapped to whole logical
            // pixels sits on a 1/ratio grid: at 200% it cannot address odd device
            // pixels at all, which put a silhouette pick one device pixel off
            // the cursor and flipped it to the adjacent face on the CI toolchain.
            int unaddressableByIntegerAim = 0;
            for(int d=0;d<=device.width();++d) {
                const qreal logical = d / ratio;
                require(CadViewport::toDevicePixelAtF(QPointF(logical,logical),ratio)==QPoint(d,d),
                        "fractional aim does not reproduce the device pixel it was aimed at");
                if(CadViewport::toDevicePixelAt(QPoint(qRound(logical),qRound(logical)),ratio).x()!=d) ++unaddressableByIntegerAim;
            }
            if(ratio==2.0) require(unaddressableByIntegerAim==(device.width()+1)/2,
                    "integer logical aim no longer misses half the device grid at 200%");
        }
    }

    // The projected model must fill and centre on the *logical* viewport at
    // any ratio. With the old logical-size declaration at 200% the model
    // occupies about a quarter of the area in the lower-left corner, which
    // fails both the extent and the centring assertion.
    static void projection() {
        CadViewport v;
        v.resize(1000,800);
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        const QSize logical = v.size();
        const auto& part = v.boxes_[0];
        double minX = 1e300,minY = 1e300,maxX = -1e300,maxY = -1e300;
        for(const double x:{part.min[0],part.max[0]})
            for(const double y:{part.min[1],part.max[1]})
                for(const double z:{part.min[2],part.max[2]}) {
                    double px = 0,py = 0;
                    v.projectLogical(gp_Pnt(x,y,z),px,py);
                    minX = std::min(minX,px);maxX = std::max(maxX,px);
                    minY = std::min(minY,py);maxY = std::max(maxY,py);
                }
        require(minX>=-1.0&&maxX<=logical.width()+1.0&&minY>=-1.0&&maxY<=logical.height()+1.0,
                "projected model escapes the logical viewport");
        const double width = maxX-minX,height = maxY-minY;
        const double fraction = std::max(width/logical.width(),height/logical.height());
        require(fraction>0.5&&fraction<1.05,"FitAll zoom does not follow the logical viewport");
        const double centreX = (minX+maxX)/2.0,centreY = (minY+maxY)/2.0;
        require(std::abs(centreX-logical.width()/2.0)<=0.12*logical.width()&&
                std::abs(centreY-logical.height()/2.0)<=0.12*logical.height(),
                "projected model is not centred in the logical viewport");
        // projectLogical, unprojectLogical and unprojectRayLogical must agree on
        // the same pixel space. OCCT's Convert pair is not an exact inverse: it
        // carries a one-pixel convention offset, so the round trip is allowed
        // one *device* pixel of drift. That offset must not grow with the ratio:
        // at 200% it stays half a logical pixel, not two.
        const qreal ratio = v.devicePixelRatioF();
        const double drift = 1.0/ratio + 1e-3;
        for(const double x:{part.min[0],part.max[0]})
            for(const double y:{part.min[1],part.max[1]}) {
                double px = 0,py = 0;
                v.projectLogical(gp_Pnt(x,y,part.max[2]),px,py);
                const QPoint pixel(qRound(px),qRound(py));
                require(pixel.x()>=0&&pixel.x()<logical.width()&&pixel.y()>=0&&pixel.y()<logical.height(),
                        "projected corner outside the logical viewport");
                double wx = 0,wy = 0,wz = 0;
                v.unprojectLogical(pixel,wx,wy,wz);
                double qx = 0,qy = 0;
                v.projectLogical(gp_Pnt(wx,wy,wz),qx,qy);
                require(std::abs(qx-pixel.x())<=drift&&std::abs(qy-pixel.y())<=drift,
                        "pixel -> world -> pixel round trip drifts beyond one device pixel: pixel "
                        +std::to_string(pixel.x())+","+std::to_string(pixel.y())
                        +" -> "+std::to_string(qx)+","+std::to_string(qy));
                double eyeX = 0,eyeY = 0,eyeZ = 0,rayX = 0,rayY = 0,rayZ = 0;
                v.unprojectRayLogical(pixel,eyeX,eyeY,eyeZ,rayX,rayY,rayZ);
                const gp_Pnt eye(eyeX,eyeY,eyeZ);
                double ex = 0,ey = 0;
                v.projectLogical(eye,ex,ey);
                require(std::abs(ex-pixel.x())<=drift&&std::abs(ey-pixel.y())<=drift,
                        "unprojected ray origin does not project back to its pixel");
                const gp_Vec ray(rayX,rayY,rayZ);
                require(ray.SquareMagnitude()>1e-12,"unprojected ray has no direction");
            }
        // Manipulator, drag handle and label padding geometry is authored in
        // logical pixels: a 75 logical pixel handle must span 75 logical pixels
        // on screen at every ratio. worldLengthForPixels is the only conversion
        // for that length, so an unscaled view_->Convert(75) would project to
        // half the size at 200% and fail here.
        const auto camera = v.view_->Camera();
        const gp_Vec right = gp_Vec(camera->Direction()).Crossed(gp_Vec(camera->Up())).Normalized();
        const gp_Pnt centre((part.min[0]+part.max[0])/2.0,(part.min[1]+part.max[1])/2.0,
                            (part.min[2]+part.max[2])/2.0);
        const double handleWorld = v.worldLengthForPixels(75.0);
        double ax = 0, ay = 0, bx = 0, by = 0;
        v.projectLogical(centre,ax,ay);
        v.projectLogical(centre.Translated(right*handleWorld),bx,by);
        require(std::abs(std::hypot(bx-ax,by-ay)-75.0)<=2.0,
                "manipulator length not preserved in logical pixels: span "
                +std::to_string(std::hypot(bx-ax,by-ay)));
    }

    // Hover picking through the adapter must find the face at its projected
    // centre at any ratio. This is a parity check, not the detector: pickAt
    // multiplies by the ratio and projectLogical divides by it, so a wrong
    // declared window size cancels out here while the window and projection
    // legs above fail. Verified by mutation: reverting the declaration to the
    // logical size fails window/projection/resize at QT_SCALE_FACTOR=2 and
    // leaves this leg green.
    static void picking() {
        CadViewport v;
        v.resize(1000,800);
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        const auto& part = v.boxes_[0];
        const gp_Pnt top((part.min[0]+part.max[0])/2.0,(part.min[1]+part.max[1])/2.0,part.max[2]);
        double px = 0,py = 0;
        v.projectLogical(top,px,py);
        const QPoint pixel(qRound(px),qRound(py));
        require(pixel.x()>=0&&pixel.x()<v.size().width()&&pixel.y()>=0&&pixel.y()<v.size().height(),
                "projected face centre outside the logical viewport");
        v.pickAt(pixel,true);
        require(v.context_->HasDetected(),"hover pick missed the face at its centre");
        const auto owner=Handle(StdSelect_BRepOwner)::DownCast(v.context_->DetectedOwner());
        require(!owner.IsNull()&&!owner->Shape().IsNull(),"hover pick detected no subshape owner");
        const TopoDS_Shape detected=owner->Shape();
        require(detected.ShapeType()==TopAbs_FACE,"hover pick did not detect a face");
        bool owned = false;
        for(TopExp_Explorer face(v.boxes_[0].shape,TopAbs_FACE);face.More();face.Next())
            if(face.Current().IsSame(detected)) owned = true;
        require(owned,"hover pick detected a face that is not part of the model");
        BRepAdaptor_Surface surface(TopoDS::Face(detected));
        require(surface.GetType()==GeomAbs_Plane&&
                std::abs(std::abs(surface.Plane().Axis().Direction().Z())-1.0)<1e-6,
                "hover pick detected a non-planar or non-horizontal face");
        v.clearHoverPick();
        require(!v.context_->HasDetected(),"hover pick sentinel did not clear detection");
        // Parity for the selection aperture: it is authored as four *logical*
        // pixels, so the same logical offsets must behave the same at every
        // ratio. The probe is measured against a projected edge, because face
        // selection ignores pixel tolerance outside the projected polygon.
        // An aperture left in device pixels would be two logical pixels wide at
        // 200%, so the three-pixel probe would come back empty only on the HiDPI
        // leg - which is the parity signal this leg is built to produce.
        v.activateAutomaticSelection(false);
        double bestLength = -1.0;
        gp_Pnt edgeMidpoint, edgeStart, edgeEnd;
        for(TopExp_Explorer it(v.boxes_[0].shape,TopAbs_EDGE);it.More();it.Next()) {
            BRepAdaptor_Curve curve(TopoDS::Edge(it.Current()));
            const auto start = curve.Value(curve.FirstParameter()).Transformed(v.boxes_[0].orientation);
            const auto end = curve.Value(curve.LastParameter()).Transformed(v.boxes_[0].orientation);
            const auto mid = curve.Value((curve.FirstParameter()+curve.LastParameter())/2.0).Transformed(v.boxes_[0].orientation);
            double sx=0,sy=0,ex=0,ey=0;
            v.projectLogical(start,sx,sy);v.projectLogical(end,ex,ey);
            const double length = std::hypot(ex-sx,ey-sy);
            if(length>bestLength) { bestLength=length; edgeStart=start; edgeEnd=end; edgeMidpoint=mid; }
        }
        double mx=0,my=0,sx=0,sy=0,ex=0,ey=0,cx=0,cy=0;
        v.projectLogical(edgeMidpoint,mx,my);
        v.projectLogical(edgeStart,sx,sy);v.projectLogical(edgeEnd,ex,ey);
        v.projectLogical(gp_Pnt((part.min[0]+part.max[0])/2.0,(part.min[1]+part.max[1])/2.0,
                                (part.min[2]+part.max[2])/2.0),cx,cy);
        const double alongX = ex-sx, alongY = ey-sy, along = std::hypot(alongX,alongY);
        require(along>50.0,"longest projected edge too short to probe the aperture");
        double normalX = -alongY/along, normalY = alongX/along;
        if((mx+normalX-cx)*(mx-cx)+(my+normalY-cy)*(my-cy) <=
            (mx-cx)*(mx-cx)+(my-cy)*(my-cy)) { normalX = -normalX; normalY = -normalY; } // point outward
        const auto detectsAt=[&](const QPoint& probe) {
            v.pickAt(probe,true);
            const bool hit=v.context_->HasDetected()&&
                v.context_->DetectedInteractive()==v.boxes_[0].presentation;
            v.context_->ClearDetected(Standard_False);return hit;
        };
        require(detectsAt(QPoint(qRound(mx+normalX*3.0),qRound(my+normalY*3.0))),
                "four logical pixel aperture not honoured at this ratio");
        require(!detectsAt(QPoint(qRound(mx+normalX*12.0),qRound(my+normalY*12.0))),
                "aperture grew past its logical budget");
        // A click aimed at the projection of a silhouette edge has to select the
        // edge itself at every ratio. Qt reports the cursor in fractional
        // logical pixels, so an aim rounded to whole logical pixels sits on a
        // two-device-pixel grid at 200%: it can land one device pixel inside
        // the outline, where the adjacent face wins the pick. The aim must
        // therefore keep the fraction and reproduce the device pixel that
        // OCCT projected the point onto.
        {
            Standard_Integer px = 0, py = 0;
            v.view_->Convert(edgeMidpoint.X(),edgeMidpoint.Y(),edgeMidpoint.Z(),px,py);
            const auto aim = CadViewport::toDevicePixelAtF(QPointF(mx,my),v.devicePixelRatioF());
            require(aim.x()==px&&aim.y()==py,
                    "fractional aim does not reproduce the projected device pixel: aim "
                    +std::to_string(aim.x())+","+std::to_string(aim.y())
                    +" projected "+std::to_string(px)+","+std::to_string(py));
            v.pickAtF(QPointF(mx,my),true);
            const auto edgeOwner=Handle(StdSelect_BRepOwner)::DownCast(v.context_->DetectedOwner());
            require(!edgeOwner.IsNull()&&!edgeOwner->Shape().IsNull(),"aim at the projected edge detected nothing");
            require(edgeOwner->Shape().ShapeType()==TopAbs_EDGE,
                    edgeOwner->Shape().ShapeType()==TopAbs_FACE
                        ? "aim at the projected edge selected the adjacent face instead of the edge"
                        : "aim at the projected edge selected a shape that is not an edge");
            bool edgeOwned = false;
            for(TopExp_Explorer it(v.boxes_[0].shape,TopAbs_EDGE);it.More();it.Next())
                if(it.Current().IsSame(edgeOwner->Shape())) edgeOwned = true;
            require(edgeOwned,"aim at the projected edge selected an edge outside the model");
            v.context_->ClearDetected(Standard_False);
        }
    }

    // Resize and a screen (ratio) change must both re-declare the window; the
    // ratio change additionally has to keep the model's logical extent by
    // scaling the orthographic zoom with the ratio.
    static void resizeAndRatio() {
        CadViewport v;
        v.resize(1000,800);
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        const qreal ratio = v.devicePixelRatioF();
        v.resize(640,480);
        QApplication::processEvents();
        Standard_Integer width = 0,height = 0;
        v.view_->Window()->Size(width,height);
        require(width==qRound(640*ratio)&&height==qRound(480*ratio),
                "resize did not follow the device pixel ratio");
        // Simulate a screen change: the drawable comes back at the other ratio
        // while the widget keeps its logical size. The standard-DPI leg covers
        // HiDPI -> standard, the QT_SCALE_FACTOR=2 leg standard -> HiDPI.
        const qreal previous = ratio>1.5?ratio/2.0:ratio*2.0;
        const Handle(Aspect_NeutralWindow) window = Handle(Aspect_NeutralWindow)::DownCast(v.view_->Window());
        require(!window.IsNull(),"the Qt/X11 path must hand OCCT a neutral window");
        window->SetSize(qRound(640*previous),qRound(480*previous));
        v.windowPixelRatio_ = previous;
        const double scaleBefore = v.view_->Scale();
        v.syncViewportWindow();
        Standard_Integer restored = 0,restoredHeight = 0;
        v.view_->Window()->Size(restored,restoredHeight);
        require(restored==qRound(640*ratio)&&restoredHeight==qRound(480*ratio),
                "screen change did not re-declare the window in device pixels");
        require(std::abs(v.windowPixelRatio_-ratio)<1e-9,"recorded window ratio not updated");
        require(std::abs(v.view_->Scale()-scaleBefore*(ratio/previous))<=1e-9*scaleBefore,
                "orthographic scale did not follow the ratio change");
        // Re-fit at the new size: the model must fill and centre on the logical
        // viewport, which is what the maintainer sees at 200% scaling.
        v.fitAll();
        QApplication::processEvents();
        const auto& part = v.boxes_[0];
        double minX = 1e300,minY = 1e300,maxX = -1e300,maxY = -1e300;
        for(const double x:{part.min[0],part.max[0]})
            for(const double y:{part.min[1],part.max[1]})
                for(const double z:{part.min[2],part.max[2]}) {
                    double px = 0,py = 0;
                    v.projectLogical(gp_Pnt(x,y,z),px,py);
                    minX = std::min(minX,px);maxX = std::max(maxX,px);
                    minY = std::min(minY,py);maxY = std::max(maxY,py);
                }
        const double fraction = std::max((maxX-minX)/v.size().width(),(maxY-minY)/v.size().height());
        require(fraction>0.5&&fraction<1.05,"model extent wrong after resize/ratio change");
        require(std::abs((minX+maxX)/2.0-v.size().width()/2.0)<=0.12*v.size().width()&&
                std::abs((minY+maxY)/2.0-v.size().height()/2.0)<=0.12*v.size().height(),
                "model not centred after resize/ratio change");
    }

    // Physical on-screen framebuffer check: the only leg that can see the
    // lower-left-quarter defect in real pixels. V3d_View::ToPixMap renders into
    // an offscreen buffer of the requested size, so it cannot expose a mismatch
    // between the declared window and the real drawable; reading the window
    // itself needs a platform that exposes window pixels.
    static void framebuffer() {
        CadViewport v;
        v.resize(1000,800);
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        QWindow* native = v.windowHandle();
        if(!native) { skip("widget has no native window"); return; }
        QScreen* screen = native->screen();
        if(!screen) { skip("native window is not attached to a QScreen"); return; }
        const qreal ratio = v.devicePixelRatioF();
        const QSize device = CadViewport::deviceWindowPixelSize(v.size(),ratio);
        const QPixmap grabbed = screen->grabWindow(quint32(native->winId()),0,0,device.width(),device.height());
        if(grabbed.width()<device.width()/2||grabbed.height()<device.height()/2) {
            skip("QScreen::grabWindow returned " + std::to_string(grabbed.width()) + "x" +
                 std::to_string(grabbed.height()) + " for the native window");
            return;
        }
        // Uninitialised framebuffer reads as black; the view background is
        // GRAY20 (~51,51,51) and the model is LIGHTGRAY, so every quadrant of
        // the drawable must be essentially free of black.
        const int width = grabbed.width(),height = grabbed.height();
        const QImage image = grabbed.toImage();
        int quadrants[4] = {0,0,0,0},black[4] = {0,0,0,0};
        for(int y=0;y<height;++y) {
            for(int x=0;x<width;++x) {
                const QColor color = image.pixelColor(x,y);
                const int index = (y<height/2?0:1)*2+(x<width/2?0:1);
                ++quadrants[index];
                if(color.red()<13&&color.green()<13&&color.blue()<13) ++black[index];
            }
        }
        for(int index=0;index<4;++index) {
            require(quadrants[index]>0,"grabbed image has an empty quadrant");
            const double blackRatio = double(black[index])/double(quadrants[index]);
            require(blackRatio<0.05,"framebuffer quadrant is black: viewport does not cover the drawable");
        }
    }

private:
    static void skip(const std::string& reason) {
        std::cout<<"SKIP viewport-pixel-scaling-framebuffer: "<<reason
                 <<" - on-screen framebuffer validation needs a real desktop session"
                 <<" (xvfb exposes no readable window pixels and Qt Wayland winId() is not an X11 window).\n";
    }
};

void runViewportPixelScalingWindow() { ViewportPixelScalingTest::windowSize(); }
void runViewportPixelScalingConversions() { ViewportPixelScalingTest::conversions(); }
void runViewportPixelScalingProjection() { ViewportPixelScalingTest::projection(); }
void runViewportPixelScalingPicking() { ViewportPixelScalingTest::picking(); }
void runViewportPixelScalingResize() { ViewportPixelScalingTest::resizeAndRatio(); }
void runViewportPixelScalingFramebuffer() { ViewportPixelScalingTest::framebuffer(); }
