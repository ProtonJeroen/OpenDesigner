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
#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <QApplication>
#include <QColor>
#include <QColorSpace>
#include <QImage>
#include <QPixmap>
#include <QScreen>
#include <QSize>
#include <QWindow>

#include <Aspect_NeutralWindow.hxx>
#include <Image_PixMap.hxx>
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
        const QSize beforeShow = v.size();
        v.show();
        QApplication::processEvents();
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
        const qreal ratio = v.devicePixelRatioF();
        // Diagnostic for the HiDPI leg: the compositor and the widget's own
        // layout minimums are what decide the size a shown window ends up with,
        // so a mismatch is only diagnosable when both are in the log, and when
        // the size from before the platform could answer is visible too.
        std::cout<<"window leg: before show size="<<beforeShow.width()<<'x'<<beforeShow.height()
                 <<" minimumSize="<<v.minimumSize().width()<<'x'<<v.minimumSize().height()
                 <<" sizeHint="<<v.sizeHint().width()<<'x'<<v.sizeHint().height()<<'\n'
                 <<"          after show size="<<v.size().width()<<'x'<<v.size().height()
                 <<" frameSize="<<v.frameSize().width()<<'x'<<v.frameSize().height()
                 <<" pos="<<v.x()<<','<<v.y()<<" dpr="<<ratio<<'\n';
        require(ratio >= 1.0,"device pixel ratio unavailable");
        const QString scaleFactor = qEnvironmentVariable("QT_SCALE_FACTOR");
        if(!scaleFactor.isEmpty() && scaleFactor.toDouble() > 1.5)
            require(ratio > 1.5,"HiDPI leg did not receive a scaled device pixel ratio");
        // The size a window ends up with is decided by the platform: resize()
        // is a request, and the compositor answers with the geometry the window
        // actually gets. Under X11 the window manager decorates the window, the
        // requested size survives, and the exact equality is kept as the GLX
        // contract. Under native Wayland with a compositor that offers no
        // decoration capabilities Qt 6.4.2 draws the frame itself, and its
        // decoration math is one device pixel wide: measured with
        // WAYLAND_DEBUG=client against weston headless/pixman, the server
        // answers xdg_toplevel.configure(0,0,array[0]), Qt then sends
        // set_window_geometry(0,0,2008,1634) for a 2000x1600 request and
        // marks an opaque region of 2002x1602, which it converts back to a
        // logical 1001x801. No OpenDesigner code participates in that
        // conversion, so the Wayland leg pins the negotiated size and asserts
        // the device-pixel chain against it exactly, while a window that came
        // back smaller than requested is still a failure.
        const QSize requested(1000,800);
        // The relaxation below is only about what the platform answers after
        // show(); the application's own request must still be what was asked
        // for, so a widget that OpenDesigner itself grew past the request cannot
        // pass under either backend. Measured under weston headless/pixman:
        // before show 1000x800 at DPR 1 and at DPR 2, after show 1000x800 and
        // 1001x801 respectively, so the extra pixel is introduced by the
        // negotiation and not by the application.
        require(beforeShow==requested,"widget was not the requested size before show: "
                +std::to_string(beforeShow.width())+"x"+std::to_string(beforeShow.height())
                +" requested 1000x800");
#ifdef OPENDESIGNER_NATIVE_WAYLAND
        require(v.size().width()>=requested.width()&&v.size().height()>=requested.height(),
                "negotiated window is smaller than requested: requested 1000x800, got "
                +std::to_string(v.size().width())+"x"+std::to_string(v.size().height())
                +" at DPR "+std::to_string(ratio));
#else
        require(v.size()==requested,"widget logical size changed under scaling: requested 1000x800, got "
                +std::to_string(v.size().width())+"x"+std::to_string(v.size().height())
                +" at DPR "+std::to_string(ratio));
#endif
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
#ifdef OPENDESIGNER_NATIVE_WAYLAND
        // Reference frame for the native backend: the empty scene, grabbed
        // before the model exists. grabFramebuffer() reads Qt's widget FBO,
        // which only holds pixels once a paint has been delivered, so the
        // event loop is spun a bounded number of times until a frame comes
        // back. Comparing the model frame against this reference is what
        // separates "the model never reached the framebuffer" from "the
        // framebuffer was already showing the model when it was first read".
        QImage emptyFrame;
        for(int attempt=0;attempt<10&&emptyFrame.isNull();++attempt) {
            v.repaint();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            QApplication::processEvents();
            emptyFrame = v.grabFramebuffer();
        }
        require(!emptyFrame.isNull(),"QOpenGLWidget::grabFramebuffer returned no frame for the empty scene");
#endif
        v.addBox();
        v.fitAll();
        QApplication::processEvents();
#ifdef OPENDESIGNER_NATIVE_WAYLAND
        // The native Wayland build renders into a QOpenGLWidget, so the drawable
        // is Qt's own framebuffer object: grabFramebuffer() reads back the very
        // FBO that OCCT was pointed at by InitWrapper()/SetDefaultFrameBuffer().
        // That is the direct GPU-integration evidence the X11 route cannot give
        // on Wayland, where winId() is not an X11 window. The readback is a
        // test-side diagnostic only; the production path never reads pixels.
        const qreal ratio = v.devicePixelRatioF();
        const QSize device = CadViewport::deviceWindowPixelSize(v.size(),ratio);
        // A Wayland repaint is delivered by the compositor, so the single
        // processEvents() pass after addBox() does not guarantee that the frame
        // holding the model is the one grabFramebuffer() returns. The event loop
        // is spun a bounded number of times until the frame differs from the
        // empty-scene reference. If it never differs, the missing repaint is
        // reported as the failure instead of being hidden.
        QImage grabbed = emptyFrame;
        int attempts = 0;
        for(int attempt=0;attempt<10;++attempt) {
            v.repaint();
            // The compositor answers a repaint request asynchronously, so the
            // event loop has to be given real time to receive the frame.
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            QApplication::processEvents();
            grabbed = v.grabFramebuffer();
            ++attempts;
            if(grabbed != emptyFrame) break;
        }
        require(grabbed != emptyFrame,"no repaint was delivered after the model was added: grabFramebuffer still returns the empty-scene frame after "+std::to_string(attempts)+" attempts");
        // Exact, not a fraction: this is the device-pixel contract the picking
        // legs depend on. Qt's widget FBO must be exactly the negotiated
        // logical window times the device pixel ratio, which is the same size
        // the leg below and CadViewport::deviceWindowPixelSize declare to
        // OCCT. A one-pixel drift here would offset every pick coordinate.
        require(!grabbed.isNull()&&grabbed.size()==device,
                "QOpenGLWidget::grabFramebuffer drawable is not the device-pixel size of the negotiated window: got "
                +std::to_string(grabbed.width())+"x"+std::to_string(grabbed.height())
                +" for "+std::to_string(device.width())+"x"+std::to_string(device.height()));
#else
        QWindow* native = v.windowHandle();
        if(!native) { skip("widget has no native window"); return; }
        QScreen* screen = native->screen();
        if(!screen) { skip("native window is not attached to a QScreen"); return; }
        const qreal ratio = v.devicePixelRatioF();
        const QSize device = CadViewport::deviceWindowPixelSize(v.size(),ratio);
        const QImage grabbed = screen->grabWindow(quint32(native->winId()),0,0,device.width(),device.height()).toImage();
        if(grabbed.width()<device.width()/2||grabbed.height()<device.height()/2) {
            skip("QScreen::grabWindow returned " + std::to_string(grabbed.width()) + "x" +
                 std::to_string(grabbed.height()) + " for the native window");
            return;
        }
#endif
        // Uninitialised framebuffer reads as black; the view background is
        // GRAY20 (~51,51,51) and the model is LIGHTGRAY, so every quadrant of
        // the drawable must be essentially free of black.
        const int width = grabbed.width(),height = grabbed.height();
        // Readback colour space. grabFramebuffer() returns the bytes stored in
        // Qt's widget attachment. If that attachment is sRGB-encoded, those bytes
        // are the linear representation of the colours OCCT wrote, and the
        // display-space threshold below would read the configured GRAY20
        // background (51) as black (8). The encoding is established from
        // evidence rather than assumed: V3d_View::ToPixMap renders the same
        // view into an OCCT-owned buffer, and the readback is only treated as
        // linear when its centre pixel is the gamma-encoded image of that
        // reference pixel. The threshold itself is not changed: it is applied
        // in display space in both cases.
        Image_PixMap occtPixels;
        const bool occtReference = v.view_->ToPixMap(occtPixels,64,64) && !occtPixels.IsEmpty();
        std::string occtCentreText = "unavailable";
        double occtR = -1.0,occtG = -1.0,occtB = -1.0;
        if(occtReference) {
            const auto color = occtPixels.PixelColor(32,32).GetRGB();
            occtR = color.Red()*255.0; occtG = color.Green()*255.0; occtB = color.Blue()*255.0;
            occtCentreText = std::to_string(std::lround(occtR))+"/"+std::to_string(std::lround(occtG))+"/"+std::to_string(std::lround(occtB));
        }
        const int grabBytesPerPixel = grabbed.depth()/8;
        const uchar* grabCentre = grabbed.constBits()
            + std::size_t(height/2)*grabbed.bytesPerLine()
            + std::size_t(width/2)*grabBytesPerPixel;
        const auto toDisplay = [](int stored){ return static_cast<int>(std::lround(255.0*std::pow(stored/255.0,1.0/2.2))); };
        const bool readbackIsLinear = occtReference
            && std::abs(toDisplay(int(grabCentre[0]))-occtR)<=3.0
            && std::abs(toDisplay(int(grabCentre[1]))-occtG)<=3.0
            && std::abs(toDisplay(int(grabCentre[2]))-occtB)<=3.0;
        // The encoding decision is printed because it is the only part of this
        // leg that cannot be reconstructed from a failure: it decides whether
        // the black threshold is applied to the stored bytes or to their
        // gamma-encoded image, and a wrong decision would otherwise be visible
        // only as an unrelated colour failure. occt_reference is what OCCT's
        // own renderer says the centre pixel is in display space; grab_centre
        // is the raw byte stored in Qt's attachment; display is that byte
        // gamma-encoded. readbackIsLinear is true only when the second pair
        // matches the first, which is what identifies a linear attachment.
        std::cout<<"framebuffer leg: readback="<<(readbackIsLinear?"linear":"display-encoded")
                 <<" occt_reference="<<occtCentreText
                 <<" grab_centre="<<int(grabCentre[0])<<"/"<<int(grabCentre[1])<<"/"<<int(grabCentre[2])
                 <<" gamma_encoded="<<toDisplay(int(grabCentre[0]))<<"/"<<toDisplay(int(grabCentre[1]))<<"/"<<toDisplay(int(grabCentre[2]))
                 <<'\n';
        const auto isBlack = [&](int r,int g,int b){
            if(readbackIsLinear) { r=toDisplay(r); g=toDisplay(g); b=toDisplay(b); }
            return r<13&&g<13&&b<13;
        };
        int quadrants[4] = {0,0,0,0},black[4] = {0,0,0,0};
        int parityBlack[4] = {0,0,0,0},parityTotal[4] = {0,0,0,0};
        int minX = width,minY = height,maxX = -1,maxY = -1;
        for(int y=0;y<height;++y) {
            for(int x=0;x<width;++x) {
                const QColor color = grabbed.pixelColor(x,y);
                const int index = (y<height/2?0:1)*2+(x<width/2?0:1);
                ++quadrants[index];
                const int parity = (y&1)*2+(x&1);
                ++parityTotal[parity];
                if(isBlack(color.red(),color.green(),color.blue())) {
                    ++black[index];
                    ++parityBlack[parity];
                } else {
                    if(x<minX) minX=x;
                    if(x>maxX) maxX=x;
                    if(y<minY) minY=y;
                    if(y>maxY) maxY=y;
                }
            }
        }
        for(int index=0;index<4;++index) {
            require(quadrants[index]>0,"grabbed image has an empty quadrant");
            const double blackRatio = double(black[index])/double(quadrants[index]);
            if(blackRatio>=0.05) {
                // Report what was actually measured instead of only the verdict.
                // The colour histogram separates "nothing was rendered" (one
                // black entry) from "the background was never painted" (black
                // plus the model colours only) and "the background was painted
                // with the wrong values" (a dark entry that is not the configured
                // GRAY20 background). The quadrant ratios, the parity classes and
                // the non-black bounding box then separate a lattice defect (one
                // parity class always black) from a coverage defect (a bbox
                // smaller than the image).
                std::map<int,int> colors;
                for(int y=0;y<height;++y) {
                    for(int x=0;x<width;++x) {
                        const QColor color = grabbed.pixelColor(x,y);
                        ++colors[(color.red()<<16)+(color.green()<<8)+color.blue()];
                    }
                }
                std::vector<std::pair<int,int>> ranked(colors.begin(),colors.end());
                std::sort(ranked.begin(),ranked.end(),
                          [](const std::pair<int,int>& a,const std::pair<int,int>& b){return a.second>b.second;});
                std::string top;
                for(std::size_t n=0;n<ranked.size()&&n<4;++n) {
                    const int rgb = ranked[n].first;
                    top += "rgb("+std::to_string((rgb>>16)&255)+","+std::to_string((rgb>>8)&255)+","+std::to_string(rgb&255)
                         +")x"+std::to_string(ranked[n].second)+" ";
                }
                // pixelColor() is colour-managed in Qt 6: if the grabbed image
                // carries a colour space, the returned components may be a
                // converted representation of the stored bytes. The stored bytes
                // are read directly here so the two can be told apart.
                const int bytesPerPixel = grabbed.depth()/8;
                const uchar* raw = grabbed.constBits()
                    + std::size_t(height/2)*grabbed.bytesPerLine()
                    + std::size_t(width/2)*bytesPerPixel;
                std::string rawBytes;
                for(int byte=0;byte<bytesPerPixel;++byte)
                    rawBytes += std::to_string(int(raw[byte]))+" ";
                // A coarse occupancy map shows the shape of the dark region: a
                // border, a half-plane, a tile grid or noise are each a different
                // defect, and the map is what tells them apart.
                std::string map;
                for(int cellY=0;cellY<10;++cellY) {
                    for(int cellX=0;cellX<20;++cellX) {
                        int cellPixels = 0,cellBlack = 0;
                        for(int y=height*cellY/10;y<height*(cellY+1)/10;++y) {
                            for(int x=width*cellX/20;x<width*(cellX+1)/20;++x) {
                                const QColor color = grabbed.pixelColor(x,y);
                                ++cellPixels;
                                if(isBlack(color.red(),color.green(),color.blue())) ++cellBlack;
                            }
                        }
                        const double cellRatio = cellPixels?double(cellBlack)/double(cellPixels):0.0;
                        map += cellRatio>0.8 ? "#" : (cellRatio>0.2 ? "+" : ".");
                    }
                    map += "|";
                }
                std::string ratios;
                for(int ratioIndex=0;ratioIndex<4;++ratioIndex) {
                    const double value = double(black[ratioIndex])/double(quadrants[ratioIndex]);
                    ratios += std::to_string(int(value*100.0)) + "% ";
                }
                // The parity classes separate a lattice pattern (a resolve or
                // sampling defect, where one pixel class is always black) from
                // scattered black (a coverage defect).
                std::string parity;
                for(int parityIndex=0;parityIndex<4;++parityIndex) {
                    const double value = double(parityBlack[parityIndex])/double(parityTotal[parityIndex]);
                    parity += std::to_string(int(value*100.0)) + "% ";
                }
                const std::string box = maxX<0 ? "none"
                    : std::to_string(minX)+".."+std::to_string(maxX)+" x "+std::to_string(minY)+".."+std::to_string(maxY);
                const std::string measured = " (image "+std::to_string(width)+"x"+std::to_string(height)
                    +" DPR "+std::to_string(ratio)
                    +" black ratios "+ratios
                    +" parity black "+parity
                    +" non-black bbox "+box
                    +" most common "+top
                    +" colorspace valid "+std::to_string(int(grabbed.colorSpace().isValid()))
                    +" srgb "+std::to_string(int(grabbed.colorSpace()==QColorSpace::SRgb))
                    +" desc '"+grabbed.colorSpace().description().toStdString()+"'"
                    +" depth "+std::to_string(grabbed.depth())
                    +" raw centre bytes "+rawBytes
                    +" ToPixMap centre "+occtCentreText
                    +" readback linear "+std::to_string(int(readbackIsLinear))
                    +" map "+map;
                throw std::runtime_error("framebuffer quadrant is black: viewport does not cover the drawable"
                    +measured);
            }
        }
    }

    // Normal window-close lifecycle. The W2c.1 EGL teardown was only source-verified:
    // the probe was stopped with SIGTERM (rc 143), which never runs the destructors,
    // and this host has no Wayland window-control tool. Hiding the widget and
    // destroying it is what the user does, and repeating the whole lifetime is the
    // only automated way to catch a context, framebuffer wrapper or presentation
    // that leaks, double-frees or poisons the next viewport.
    // Qt delivers the first paint of a freshly shown window asynchronously, and
    // under a loaded parallel CTest run that can outlast a single event-loop pass,
    // so each show() is followed by a bounded wait. The assertions below still
    // require the viewer and the window to be there; only the wait is bounded.
    static void settleAfterShow(CadViewport& v) {
        for(int pass=0;pass<20;++pass) {
            QApplication::processEvents();
            if(!v.view_.IsNull()) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QApplication::processEvents();
    }
    static void windowCloseLifecycle() {
        for(int cycle = 1;cycle<=3;++cycle) {
            CadViewport v;
            v.resize(640,480);
            v.show();
            settleAfterShow(v);
            require(!v.view_.IsNull(),"cycle "+std::to_string(cycle)+": viewer not initialised after show");
            v.addBox();
            v.fitAll();
            QApplication::processEvents();
            const qreal ratio = v.devicePixelRatioF();
            Standard_Integer width = 0,height = 0;
            v.view_->Window()->Size(width,height);
            require(width==qRound(640*ratio)&&height==qRound(480*ratio),
                    "cycle "+std::to_string(cycle)+": OCCT window not declared in device pixels");
            const auto pickCentre=[&]() {
                const auto& part = v.boxes_[0];
                double cx=0,cy=0;
                v.projectLogical(gp_Pnt((part.min[0]+part.max[0])/2.0,(part.min[1]+part.max[1])/2.0,
                                        (part.min[2]+part.max[2])/2.0),cx,cy);
                v.pickAt(QPoint(qRound(cx),qRound(cy)),true);
                const bool hit=v.context_->HasDetected()&&
                    v.context_->DetectedInteractive()==part.presentation;
                v.context_->ClearDetected(Standard_False);
                return hit;
            };
            require(pickCentre(),"cycle "+std::to_string(cycle)+": centre pick did not select the model");
            // Release the compositor window, then take it back: this is the
            // framebuffer-recreation path a user hits by closing and reopening.
            v.hide();
            QApplication::processEvents();
            v.show();
            settleAfterShow(v);
            v.fitAll();
            QApplication::processEvents();
            v.view_->Window()->Size(width,height);
            require(width==qRound(640*ratio)&&height==qRound(480*ratio),
                    "cycle "+std::to_string(cycle)+": window not re-declared after hide/show");
            require(pickCentre(),"cycle "+std::to_string(cycle)+": pick failed after hide/show");
        }   // ~CadViewport runs here: viewer, context and framebuffer wrapper
        std::cout<<"window-close lifecycle: 3 create/render/pick/hide/show/destroy cycles passed\n";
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
void runWindowCloseLifecycle() { ViewportPixelScalingTest::windowCloseLifecycle(); }
