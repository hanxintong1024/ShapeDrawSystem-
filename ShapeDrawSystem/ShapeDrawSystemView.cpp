#include "pch.h"
#include "ShapeDrawSystemView.h"
#include "Shape.h"
#include <Gdiplus.h>
#include "resource.h"
#include "CSetPenSizeDialog.h"
using namespace Gdiplus;

// 必须添加：实现MFC动态创建宏
IMPLEMENT_DYNCREATE(CShapeDrawSystemView, CView)


// 全局图形集合
std::vector<Shape*> g_shapes;
Shape* g_selectedShape = nullptr;
PointF g_dragStartPos;



// GDI+初始化（改为静态函数，避免全局变量初始化顺序问题）
ULONG_PTR g_gdiplusToken = 0;
void InitGdiplus() {
    if (g_gdiplusToken == 0) {
        GdiplusStartupInput input;
        input.GdiplusVersion = 1;
        input.DebugEventCallback = NULL;
        input.SuppressBackgroundThread = FALSE;
        GdiplusStartup(&g_gdiplusToken, &input, NULL);
    }
}


// 构造函数
CShapeDrawSystemView::CShapeDrawSystemView() {
    InitGdiplus();
    m_PenSize = 1;                     //线形
    m_PenColor = RGB(0, 0, 0);         //颜色
    m_PointBegin = CPoint(0, 0);
    m_PointEnd = CPoint(0, 0);
    m_isDrawing = false;               // 重置绘制中状态

    // 多折线初始化绘制变量
    m_isDrawingPolyline = false;
    m_polylinePoints.clear();
    m_polylineLastPoint = CPoint(0, 0);

    // 初始化多边形绘制变量
    m_isDrawingPolygon = false;
    m_polygonLastPoint = CPoint(0, 0);

    // 初始化三角形绘制变量
    m_isDrawingTriangle = false;
    m_trianglePoints.clear();
    m_triangleLastPoint = CPoint(0, 0);

    // 移动功能初始化
    m_isDraggingShape = false;
    m_draggedShape = nullptr;
    m_dragStartPoint = CPoint(0, 0);
    m_shapeStartPos = PointF(0, 0);

    //初始化圆预览变量
    m_circleLastRadius = 0;
}


// 析构函数
CShapeDrawSystemView::~CShapeDrawSystemView() {
    if (g_gdiplusToken != 0) {
        GdiplusShutdown(g_gdiplusToken);
        g_gdiplusToken = 0;
    }

    // 释放图形内存
    for (auto s : g_shapes) {
        if (s) delete s;
    }
    g_shapes.clear();

}


// 绘制函数
void CShapeDrawSystemView::OnDraw(CDC* pDC) {
    Gdiplus::Graphics g(pDC->GetSafeHdc());
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    for (auto shape : g_shapes) {
        shape->Draw(&g);
        CString info = shape->GetInfo();

        // 修复：CString转Unicode（兼容多字节/Unicode字符集）
        Gdiplus::Font font(L"微软雅黑", 12, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush textBrush(Gdiplus::Color(255, 0, 0, 0));

        // 关键：将CString转换为LPCWSTR（宽字符）
        g.DrawString(
            (LPCWSTR)info,                // 字符集转换
            info.GetLength(),             // 字符串长度
            &font,                        // 字体
            Gdiplus::PointF(shape->GetPos().X, shape->GetPos().Y - 20),
            &textBrush                    // 文本画刷
        );
    }
}


// 添加线段
void CShapeDrawSystemView::OnAddLine() {
    m_isDrawing = false; // 重置绘制状态
    m_DrawType = DrawType::Line;
}


//添加多折线
void CShapeDrawSystemView::OnAddPolyline()
{
    // 重置其他绘制状态
    m_DrawType = DrawType::Polyline;
    m_isDrawing = false;              // 关闭普通绘制状态
    m_isDrawingPolygon = false;       // 关闭多边形绘制状态
    m_isDrawingTriangle = false;      // 关闭三角形绘制状态
    m_isDrawingPolyline = true;       // 开启多折线绘制状态
    m_polylinePoints.clear();         // 清空历史顶点
    m_polylineLastPoint = CPoint(0, 0); // 重置预览顶点

    AfxMessageBox(_T("请依次左键单击添加多折线顶点（至少2个），右键单击结束绘制！"));
}



// 添加矩形
void CShapeDrawSystemView::OnAddRectangle() {
    m_isDrawing = false; // 重置绘制状态
    m_DrawType = DrawType::RectangleShape;
}


// 添加圆
void CShapeDrawSystemView::OnAddCircle() {
    m_isDrawing = false; // 重置绘制状态
    m_DrawType = DrawType::Circle;
    m_circleLastRadius = 0;
}


// 添加三角形
void CShapeDrawSystemView::OnAddTriangle() {

    // 重置其他绘制状态
    m_DrawType = DrawType::Triangle;
    m_isDrawing = false;              // 关闭普通绘制状态
    m_isDrawingPolygon = false;       // 关闭多边形绘制状态
    m_isDrawingTriangle = true;       // 开启三角形绘制状态
    m_trianglePoints.clear();         // 清空历史顶点
    m_triangleLastPoint = CPoint(0, 0); // 重置预览顶点

    AfxMessageBox(_T("请依次点击3次鼠标添加三角形顶点，第3次点击自动结束绘制！"));    // 提示用户操作
}


// 三角形结束绘制
void CShapeDrawSystemView::FinishTriangleDrawing()
{
    // 验证顶点数量（固定3个）
    if (m_trianglePoints.size() != 3) {
        AfxMessageBox(_T("三角形必须有3个顶点！"));
        m_trianglePoints.clear();
        m_isDrawingTriangle = false;
        m_DrawType = DrawType::None;
        return;
    }

    //绘制最终的三角形
    CClientDC dc(this);
    CPen newpen, * oldpen;
    newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
    oldpen = dc.SelectObject(&newpen);
    dc.SelectStockObject(NULL_BRUSH);                   // 无填充

    // 1. 绘制三角形的三条边（闭合）
    dc.MoveTo(m_trianglePoints[0]);
    dc.LineTo(m_trianglePoints[1]);
    dc.MoveTo(m_trianglePoints[2]);
    dc.LineTo(m_trianglePoints[0]);

    // 2. 转换顶点为GDI+格式（拆分为三个独立顶点）
    PointF p1((float)m_trianglePoints[0].x, (float)m_trianglePoints[0].y);
    PointF p2((float)m_trianglePoints[1].x, (float)m_trianglePoints[1].y);
    PointF p3((float)m_trianglePoints[2].x, (float)m_trianglePoints[2].y);

    // 3. 转换颜色和笔宽
    Gdiplus::Color gdiColor(
        GetRValue(m_PenColor),
        GetGValue(m_PenColor),
        GetBValue(m_PenColor)
    );
    float penWidth = (float)this->m_PenSize;

    // 4. 创建 Triangle 对象并添加到全局集合
    g_shapes.push_back(new Triangle(
        _T("三角形"),          // CString name
        gdiColor,              // Color color
        DashStyleSolid,        // DashStyle lineStyle
        p1,                    // PointF p1（第一个顶点，传递给AreaShape父类）
        p2,                    // PointF p2（第二个顶点）
        p3,                    // PointF p3（第三个顶点）
        penWidth               // float penWidth（笔宽，传递给AreaShape父类）
    ));

    // 5. 重置状态
    dc.SelectObject(oldpen);
    m_isDrawingTriangle = false;
    m_trianglePoints.clear();
    m_DrawType = DrawType::None;
    Invalidate(); // 刷新视图显示信息
}


// 添加椭圆
void CShapeDrawSystemView::OnAddEllipse() {
    m_isDrawing = false; // 重置绘制状态
    m_DrawType = DrawType::EllipseShape;

}


//添加多边形
void CShapeDrawSystemView::OnAddPolygon()
{

    // 重置其他绘制状态
    m_DrawType = DrawType::Polygon;
    m_isDrawing = false;          // 关闭普通绘制状态
    m_isDrawingPolygon = true;    // 开启多边形绘制状态
    m_polygonPoints.clear();      // 清空历史顶点
    m_polygonLastPoint = CPoint(0, 0); // 重置最后顶点

    // 提示用户操作
    AfxMessageBox(_T("请依次左键单击鼠标添加多边形顶点，右键单机鼠标结束绘制！"));
}


//修改颜色
void CShapeDrawSystemView::OnSetColor()
{
    CColorDialog dlg;
    if (IDOK == dlg.DoModal()) {
        m_PenColor = dlg.GetColor();
    }

}


//修改线型
void CShapeDrawSystemView::OnSetPenSize()
{
    CSetPenSizeDialog dlg;
    if (IDOK == dlg.DoModal()) {
        this->m_PenSize = dlg.m_PenSize;
    }

}


// 鼠标左键按下
void CShapeDrawSystemView::OnLButtonDown(UINT nFlags, CPoint point) {
    PointF mousePos((float)point.x, (float)point.y);
    g_selectedShape = nullptr;

    // 处理图形移动
    if (!m_isDrawing && !m_isDrawingPolygon && !m_isDrawingTriangle) {
        PointF mousePos((float)point.x, (float)point.y);
        // 从后往前检测（最新绘制的图形优先）
        for (auto it = g_shapes.rbegin(); it != g_shapes.rend(); ++it) {
            Shape* shape = *it;
            if (shape->HitTest(mousePos)) {
                m_isDraggingShape = true;
                m_draggedShape = shape;
                m_dragStartPoint = point;
                m_shapeStartPos = shape->GetPos();
                g_selectedShape = shape;
                CView::OnLButtonDown(nFlags, point);
                return;
            }
        }
        g_selectedShape = nullptr;
        m_draggedShape = nullptr;
    }

    // 三角形绘制逻辑
    if (m_DrawType == DrawType::Triangle && m_isDrawingTriangle) {

        // 添加顶点到集合
        m_trianglePoints.push_back(point);
        m_triangleLastPoint = point;

        // 第3次点击：自动结束绘制，创建三角形对象
        if (m_trianglePoints.size() == 3) {
            FinishTriangleDrawing(); // 封装结束绘制逻辑（见下文）
            return;
        }

        // 刷新视图，实时显示已绘制的边
        Invalidate();
        CView::OnLButtonDown(nFlags, point);
        return;
    }

    // 多边形绘制逻辑
    if (m_DrawType == DrawType::Polygon && m_isDrawingPolygon) {

        // 添加顶点到集合
        m_polygonPoints.push_back(point);
        m_polygonLastPoint = point;

        // 刷新视图，实时显示已绘制的边
        Invalidate();
        CView::OnLButtonDown(nFlags, point);
        return;
    }

    //多折线绘制逻辑=
    if (m_DrawType == DrawType::Polyline && m_isDrawingPolyline) {
        // 添加顶点到集合
        m_polylinePoints.push_back(point);
        m_polylineLastPoint = point;

        // 刷新视图，实时显示已绘制的折线段
        Invalidate();
        CView::OnLButtonDown(nFlags, point);
        return;
    }

    // 处理其他图形绘制逻辑
    else {
        m_isDrawing = true; // 标记开始绘制
        m_PointBegin = point; // 重置绘制起点为当前鼠标位置
        m_PointEnd = point;   // 终点初始和起点一致
    }

    CView::OnLButtonDown(nFlags, point);
}


// 鼠标移动
void CShapeDrawSystemView::OnMouseMove(UINT nFlags, CPoint point) {

    // 图形拖动逻辑
    if (m_isDraggingShape && m_draggedShape) {
        float dx = (float)(point.x - m_dragStartPoint.x);
        float dy = (float)(point.y - m_dragStartPoint.y);
        PointF newPos(m_shapeStartPos.X + dx, m_shapeStartPos.Y + dy);
        m_draggedShape->MoveTo(newPos);
        Invalidate();
        CView::OnMouseMove(nFlags, point);
        return;
    }

    // 三角形实时预览逻辑
    if (m_DrawType == DrawType::Triangle && m_isDrawingTriangle && !m_trianglePoints.empty()) {
        if (nFlags & MK_LBUTTON) {
            CClientDC dc(this);
            CPen newpen, * oldpen;
            newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
            oldpen = dc.SelectObject(&newpen);
            dc.SetROP2(R2_NOTXORPEN); // 异或模式，避免残留

            // 擦除上一次的预览线
            if (m_triangleLastPoint != CPoint(0, 0) && m_trianglePoints.size() < 3) {
                dc.MoveTo(m_trianglePoints.back());
                dc.LineTo(m_triangleLastPoint);
            }

            // 绘制新的预览线（最后一个顶点到当前鼠标位置）
            dc.MoveTo(m_trianglePoints.back());
            dc.LineTo(point);
            m_triangleLastPoint = point;

            dc.SelectObject(oldpen);
        }
        CView::OnMouseMove(nFlags, point);
        return;
    }

    // 多边形实时预览逻辑
    if (m_DrawType == DrawType::Polygon && m_isDrawingPolygon && !m_polygonPoints.empty()) {
        if (nFlags & MK_LBUTTON) { // 仅在按住左键时预览
            CClientDC dc(this);
            CPen newpen, * oldpen;
            newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
            oldpen = dc.SelectObject(&newpen);

            // 设置异或模式，避免重复绘制残留
            dc.SetROP2(R2_NOTXORPEN);

            // 擦除上一次的预览线
            if (m_polygonLastPoint != CPoint(0, 0)) {
                dc.MoveTo(m_polygonPoints.back());
                dc.LineTo(m_polygonLastPoint);
            }

            // 绘制新的预览线（最后一个顶点到当前鼠标位置）
            dc.MoveTo(m_polygonPoints.back());
            dc.LineTo(point);

            // 记录当前预览终点
            m_polygonLastPoint = point;

            dc.SelectObject(oldpen);
        }
        CView::OnMouseMove(nFlags, point);
        return;
    }

    // 多折线实时预览逻辑
    if (m_DrawType == DrawType::Polyline && m_isDrawingPolyline && !m_polylinePoints.empty()) {
        if (nFlags & MK_LBUTTON) {
            CClientDC dc(this);
            CPen newpen, * oldpen;
            newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
            oldpen = dc.SelectObject(&newpen);
            dc.SetROP2(R2_NOTXORPEN); // 异或模式，避免残留

            // 擦除上一次的预览线
            if (m_polylineLastPoint != CPoint(0, 0)) {
                dc.MoveTo(m_polylinePoints.back());
                dc.LineTo(m_polylineLastPoint);
            }

            // 绘制新的预览线（最后一个顶点到当前鼠标位置）
            dc.MoveTo(m_polylinePoints.back());
            dc.LineTo(point);
            m_polylineLastPoint = point;

            dc.SelectObject(oldpen);
        }
        CView::OnMouseMove(nFlags, point);
        return;
    }

    //其他图形绘制
    if (nFlags & MK_LBUTTON) {
        CClientDC dc(this);
        CPen newpen, * oldpen;
        newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
        oldpen = dc.SelectObject(&newpen);

        switch (m_DrawType) {
        case DrawType::Line:;                //线段
            dc.SetROP2(R2_NOTXORPEN);

            dc.MoveTo(m_PointBegin);
            dc.LineTo(m_PointEnd);

            dc.MoveTo(m_PointBegin);
            dc.LineTo(point);

            m_PointEnd = point;
            break;

        case DrawType::RectangleShape:        //矩形
        {
            dc.SetROP2(R2_NOTXORPEN);
            dc.SelectStockObject(5);

            CRect rectP1(m_PointBegin, m_PointEnd);
            dc.Rectangle(rectP1);

            CRect rectP2(m_PointBegin, point);
            dc.Rectangle(rectP2);

            m_PointEnd = point;

            break;
        }

        case DrawType::EllipseShape:            //椭圆
        {
            dc.SetROP2(R2_NOTXORPEN);
            dc.SelectStockObject(5);

            CRect rectP1(m_PointBegin, m_PointEnd);
            dc.Ellipse(rectP1);

            CRect rectP2(m_PointBegin, point);
            dc.Ellipse(rectP2);

            m_PointEnd = point;

            break;
        }

        case DrawType::Circle:                //圆
        {
            dc.SetROP2(R2_NOTXORPEN);
            dc.SelectStockObject(NULL_BRUSH);

            // 1. 先擦除上一次的预览圆（关键：用记录的上一次半径）
            if (m_circleLastRadius > 0) {
                CRect rectErase(
                    m_PointBegin.x - m_circleLastRadius,
                    m_PointBegin.y - m_circleLastRadius,
                    m_PointBegin.x + m_circleLastRadius,
                    m_PointBegin.y + m_circleLastRadius
                );
                dc.Ellipse(rectErase); // 擦除上一次的圆
            }

            // 2. 计算当前半径（取鼠标偏移的较小值，保证正圆）
            int dx = abs(point.x - m_PointBegin.x);
            int dy = abs(point.y - m_PointBegin.y);
            int currentRadius = min(dx, dy);

            // 3. 绘制当前预览圆
            if (currentRadius > 0) {
                CRect rectDraw(
                    m_PointBegin.x - currentRadius,
                    m_PointBegin.y - currentRadius,
                    m_PointBegin.x + currentRadius,
                    m_PointBegin.y + currentRadius
                );
                dc.Ellipse(rectDraw); // 绘制当前圆
            }

            // 4. 记录本次半径，用于下一次擦除
            m_circleLastRadius = currentRadius;
            // 同时更新m_PointEnd，供OnLButtonUp使用
            m_PointEnd.x = currentRadius;
            m_PointEnd.y = currentRadius;
            break;
        }

        case DrawType::Eraser:
        {
            // 橡皮擦大小
            int eraserSize = m_PenSize;
            // 创建橡皮擦预览圆
            CRect eraserRect(
                point.x - eraserSize / 2,
                point.y - eraserSize / 2,
                point.x + eraserSize / 2,
                point.y + eraserSize / 2
            );

            // 绘制橡皮擦预览（半透明灰色圆，仅视觉提示）
            CPen eraserPen(PS_SOLID, 1, RGB(160, 160, 160));
            CBrush eraserBrush(RGB(200, 200, 200));
            CPen* pOldEraserPen = dc.SelectObject(&eraserPen);
            CBrush* pOldEraserBrush = dc.SelectObject(&eraserBrush);
            dc.Ellipse(eraserRect);
            dc.SelectObject(pOldEraserPen);
            dc.SelectObject(pOldEraserBrush);

            // 转换鼠标位置为GDI+ PointF
            PointF mousePos((float)point.x, (float)point.y);

            // 遍历图形集合，检测是否命中（从后往前遍历，保证最新图形优先）
            for (auto it = g_shapes.begin(); it != g_shapes.end();) {
                Shape* shape = *it;
                // 检测鼠标是否在图形范围内（使用Shape的HitTest方法）
                if (shape->HitTest(mousePos)) {
                    // 命中则删除图形并释放内存
                    delete shape;
                    // 从集合中移除
                    it = g_shapes.erase(it);
                    // 刷新视图
                    Invalidate();
                }
                else {
                    ++it;
                }
            }
            break;
        }
        }
        dc.SelectObject(oldpen);
    }

    CView::OnMouseMove(nFlags, point);
}


// 鼠标左键抬起
void CShapeDrawSystemView::OnLButtonUp(UINT nFlags, CPoint point)
{
    // 结束图形拖动
    if (m_isDraggingShape) {
        m_isDraggingShape = false;
        m_draggedShape = nullptr;
        Invalidate();
        CView::OnLButtonUp(nFlags, point);
        return;
    }

    // 绘制临时图形
    CClientDC dc(this);
    CPen newpen, * oldpen;
    newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
    oldpen = dc.SelectObject(&newpen);

    // 转换颜色格式（COLORREF转Gdiplus::Color）
    Gdiplus::Color gdiColor(
        GetRValue(m_PenColor),
        GetGValue(m_PenColor),
        GetBValue(m_PenColor)
    );

    // 转换点坐标（CPoint转PointF）
    PointF p1((float)m_PointBegin.x, (float)m_PointBegin.y);
    PointF p2((float)point.x, (float)point.y);

    //将 m_PenSize 转为 float（GDI+ Pen 宽度为浮点数）
    float penWidth = (float)this->m_PenSize;

    switch (m_DrawType) {
    case DrawType::Line:
        dc.MoveTo(m_PointBegin);
        dc.LineTo(point);
        // 创建线段对象：新增 penWidth 参数
        g_shapes.push_back(new Line(
            _T("线段"),
            gdiColor,
            DashStyleSolid,
            p1,
            p2,
            penWidth  // 传递当前设置的笔宽
        ));
        break;

    case DrawType::RectangleShape: {
        dc.SelectStockObject(PS_NULL);
        CRect rectP2(m_PointBegin, point);
        dc.Rectangle(rectP2);

        //统一计算矩形的左上角和宽高（确保宽高为正）
        float left = min(p1.X, p2.X);       // 取最小X作为左上角X
        float top = min(p1.Y, p2.Y);        // 取最小Y作为左上角Y
        float width = abs(p2.X - p1.X);     // 宽度为正
        float height = abs(p2.Y - p1.Y);    // 高度为正
        PointF rectTopLeft(left, top);      // 修正后的左上角

        // 创建矩形对象：使用左上角和正宽高
        g_shapes.push_back(new RectangleShape(
            _T("矩形"),
            gdiColor,
            DashStyleSolid,
            rectTopLeft,
            width,
            height,
            penWidth      // 传递当前设置的笔宽
        ));
        break;
    }

    case DrawType::EllipseShape: {
        dc.SelectStockObject(PS_NULL);
        CRect rectP2(m_PointBegin, point);
        dc.Ellipse(rectP2);
        //统一计算椭圆的外接矩形（确保宽高为正）
        float left = min(p1.X, p2.X);
        float top = min(p1.Y, p2.Y);
        float width = abs(p2.X - p1.X);
        float height = abs(p2.Y - p1.Y);

        //椭圆中心点基于外接矩形计算
        PointF center(
            left + width / 2,    // 外接矩形中心X
            top + height / 2     // 外接矩形中心Y
        );

        // 创建椭圆对象
        g_shapes.push_back(new EllipseShape(
            _T("椭圆"),
            gdiColor,
            DashStyleSolid,
            center,
            width,
            height,
            penWidth  // 传递当前设置的笔宽
        ));
        break;
    }

    case DrawType::Circle:
    {
        dc.SelectStockObject(PS_NULL);
        // 获取预览阶段记录的半径
        float radius = (float)m_PointEnd.x;
        // 圆心和预览阶段一致（m_PointBegin）
        PointF center((float)m_PointBegin.x, (float)m_PointBegin.y);

        // 绘制最终圆
        CRect rectP2(
            (int)(center.X - radius),
            (int)(center.Y - radius),
            (int)(center.X + radius),
            (int)(center.Y + radius)
        );
        dc.Ellipse(rectP2);

        // 创建圆形对象
        g_shapes.push_back(new Circle(
            _T("圆"),
            gdiColor,
            DashStyleSolid,
            center,
            radius,
            penWidth
        ));

        // 重置圆预览状态
        m_circleLastRadius = 0;
        break;
    }
    }

    dc.SelectObject(oldpen);
    m_isDrawing = false;  // 结束绘制状态
    Invalidate();         // 刷新视图显示信息

    CView::OnLButtonUp(nFlags, point);
}


void CShapeDrawSystemView::OnRButtonDown(UINT nFlags, CPoint point)
{
    // 仅在多边形绘制模式下生效
    if (m_DrawType == DrawType::Polygon && m_isDrawingPolygon) {

        // 验证顶点数量（至少3个顶点才能构成多边形）
        if (m_polygonPoints.size() < 3) {
            AfxMessageBox(_T("多边形至少需要3个顶点！"));
            m_polygonPoints.clear();
            m_isDrawingPolygon = false;
            m_DrawType = DrawType::None;
            CView::OnRButtonDown(nFlags, point);
            return;
        }

        // 绘制最终的多边形
        CClientDC dc(this);
        CPen newpen, * oldpen;
        newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
        oldpen = dc.SelectObject(&newpen);
        dc.SelectStockObject(NULL_BRUSH); // 无填充

        // 绘制多边形的所有边（闭合图形）
        for (int i = 0; i < m_polygonPoints.size() - 1; i++) {
            dc.MoveTo(m_polygonPoints[i]);
            dc.LineTo(m_polygonPoints[i + 1]);
        }
        // 闭合最后一条边（最后一个顶点到第一个顶点）
        dc.MoveTo(m_polygonPoints.back());
        dc.LineTo(m_polygonPoints[0]);

        // 转换顶点为GDI+格式，创建Polygon对象
        std::vector<PointF> gdiPoints;
        for (auto& p : m_polygonPoints) {
            gdiPoints.push_back(PointF((float)p.x, (float)p.y));
        }

        // 转换颜色和笔宽
        Gdiplus::Color gdiColor(
            GetRValue(m_PenColor),
            GetGValue(m_PenColor),
            GetBValue(m_PenColor)
        );
        float penWidth = (float)this->m_PenSize;

        // 计算多边形中心点（用于显示信息）
        PointF center(0, 0);
        for (auto& p : gdiPoints) {
            center.X += p.X;
            center.Y += p.Y;
        }
        center.X /= gdiPoints.size();
        center.Y /= gdiPoints.size();

        // 3. 添加到全局图形集合
        g_shapes.push_back(new PolygonShape(
            _T("多边形"),
            gdiColor,
            DashStyleSolid,
            center,
            gdiPoints,
            penWidth
        ));

        // 4. 重置状态
        dc.SelectObject(oldpen);
        m_isDrawingPolygon = false;
        m_polygonPoints.clear();
        m_DrawType = DrawType::None;
        Invalidate(); // 刷新视图
    }


    // 多折线结束逻辑
    else if (m_DrawType == DrawType::Polyline && m_isDrawingPolyline) {
        // 验证顶点数量（至少2个顶点才能构成折线）
        if (m_polylinePoints.size() < 2) {
            AfxMessageBox(_T("多折线至少需要2个顶点！"));
            m_polylinePoints.clear();
            m_isDrawingPolyline = false;
            m_DrawType = DrawType::None;
            CView::OnRButtonDown(nFlags, point);
            return;
        }

        // 绘制最终的多折线（MFC DC临时绘制，和GDI+绘制逻辑一致）
        CClientDC dc(this);
        CPen newpen, * oldpen;
        newpen.CreatePen(PS_SOLID, m_PenSize, m_PenColor);
        oldpen = dc.SelectObject(&newpen);
        dc.SelectStockObject(NULL_BRUSH); // 无填充

        // 绘制多折线的所有线段（不闭合）
        for (int i = 0; i < m_polylinePoints.size() - 1; i++) {
            dc.MoveTo(m_polylinePoints[i]);
            dc.LineTo(m_polylinePoints[i + 1]);
        }

        // 转换顶点为GDI+格式（CPoint -> PointF）
        std::vector<PointF> gdiPoints;
        for (auto& p : m_polylinePoints) {
            gdiPoints.push_back(PointF((float)p.x, (float)p.y));
        }

        // 转换颜色（COLORREF -> Gdiplus::Color）
        Gdiplus::Color gdiColor(
            GetRValue(m_PenColor),
            GetGValue(m_PenColor),
            GetBValue(m_PenColor)
        );
        float penWidth = (float)this->m_PenSize;


        // 创建多折线对象并添加到全局集合
        g_shapes.push_back(new class::Polyline(
            _T("多折线"),                // 图形名称
            gdiColor,                    // 颜色
            DashStyleSolid,              // 线型（实线）
            gdiPoints[0],                // 基准位置（第一个顶点，适配Polyline类构造函数）
            gdiPoints,                   // 所有顶点集合
            penWidth                     // 笔宽
        ));

        // 重置状态
        dc.SelectObject(oldpen);
        m_isDrawingPolyline = false;
        m_polylinePoints.clear();
        m_DrawType = DrawType::None;
        Invalidate(); // 刷新视图
    }

    CView::OnRButtonDown(nFlags, point);
}


void CShapeDrawSystemView::OnClearAllShapes()
{
    if (AfxMessageBox(_T("确定清空所有图形吗？"), MB_YESNO) == IDYES) {
        // 释放所有图形内存
        for (auto s : g_shapes) {
            if (s != nullptr) { // 新增检查
                delete s;
            }
        }
        g_shapes.clear();
        Invalidate();
    }
}


void CShapeDrawSystemView::OnSetEraser()
{
    m_DrawType = DrawType::Eraser;
    // 重置其他绘制状态
    m_isDrawing = false;
    m_isDrawingPolygon = false;
    m_isDrawingTriangle = false;
}


void CShapeDrawSystemView::OnFileOpen()
{

    m_DrawType = DrawType::myLoadImage;
    CString filter, strPath;
    filter = _T("bmp图片(*.bmp)|*.bmp|所有文件(*.*)|*.*||");

    CFileDialog dlg(TRUE, _T("bmp"), NULL,
        OFN_HIDEREADONLY | OFN_FILEMUSTEXIST, filter);

    if (dlg.DoModal() == IDOK)
    {
        strPath = dlg.GetPathName();

        // 使用GDI+加载图片获取尺寸
        Gdiplus::Image* tempImage = Gdiplus::Image::FromFile((WCHAR*)(LPCTSTR)strPath);
        if (!tempImage)
        {
            AfxMessageBox(_T("图片加载失败！"));
            return;
        }

        int width = tempImage->GetWidth();
        int height = tempImage->GetHeight();
        delete tempImage; // 临时对象释放

        //创建图片形状对象，添加到全局集合
        PointF imagePos(10.0f, 10.0f); // 默认显示位置
        g_shapes.push_back(new ImageShape(
            _T("图片"),
            imagePos,
            strPath,
            width,
            height
        ));

        //刷新视图，触发OnDraw绘制所有图形（包括图片）
        Invalidate();

        AfxMessageBox(_T("图片导入成功！可拖动调整位置"));
    }
}


void CShapeDrawSystemView::OnFileSaveAs()
{
    // 基础检查 
    if (!IsWindow(GetSafeHwnd()))
    {
        AfxMessageBox(_T("错误：窗口未初始化！"));
        return;
    }

    // 弹出保存对话框
    CString filter = _T("BMP图片(*.bmp)|*.bmp|所有文件(*.*)|*.*||");
    CFileDialog dlg(FALSE, _T("bmp"), _T("drawing.bmp"),
        OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT, filter, this);

    if (dlg.DoModal() != IDOK)
        return;
    CString savePath = dlg.GetPathName();

    // 获取画布尺寸
    CRect clientRect;
    GetClientRect(&clientRect);
    int width = clientRect.Width();
    int height = clientRect.Height();
    if (width <= 0 || height <= 0)
    {
        AfxMessageBox(_T("错误：画布尺寸无效！"));
        return;
    }

    // 初始化GDI+ 
    if (g_gdiplusToken == 0)
        InitGdiplus();

    // 资源声明
    CDC* pScreenDC = GetDC();
    if (pScreenDC == nullptr)
    {
        AfxMessageBox(_T("错误：获取屏幕DC失败！"));
        return;
    }

    // 内存DC（创建失败则直接释放ScreenDC）
    CDC memDC;
    if (!memDC.CreateCompatibleDC(pScreenDC))
    {
        AfxMessageBox(_T("错误：创建内存DC失败！"));
        ReleaseDC(pScreenDC); // 分段清理
        return;
    }

    // 初始化BITMAPINFO（24位真彩色，负高度避免反转）
    BITMAPINFO bmpInfo = { 0 };
    bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpInfo.bmiHeader.biWidth = width;
    bmpInfo.bmiHeader.biHeight = -height; // 负高度：从上到下存储
    bmpInfo.bmiHeader.biPlanes = 1;
    bmpInfo.bmiHeader.biBitCount = 24;
    bmpInfo.bmiHeader.biCompression = BI_RGB;

    // 创建DIB位图（失败则清理DC）
    BYTE* pBmpData = nullptr;
    HBITMAP hMemBmp = CreateDIBSection(
        pScreenDC->GetSafeHdc(),
        &bmpInfo,
        DIB_RGB_COLORS,
        (void**)&pBmpData,
        nullptr,
        0
    );
    if (hMemBmp == nullptr || pBmpData == nullptr)
    {
        AfxMessageBox(_T("错误：创建位图失败！"));
        memDC.DeleteDC();     // 清理内存DC
        ReleaseDC(pScreenDC); // 清理屏幕DC
        return;
    }

    // 关联MFC位图对象（失败则清理位图+DC）
    CBitmap memBmp;
    memBmp.Attach(hMemBmp);
    CBitmap* pOldBmp = memDC.SelectObject(&memBmp);
    if (pOldBmp == nullptr)
    {
        AfxMessageBox(_T("错误：选择位图到DC失败！"));
        memBmp.Detach();
        DeleteObject(hMemBmp);
        memDC.DeleteDC();
        ReleaseDC(pScreenDC);
        return;
    }

    // GDI+绘制图形
    HDC hMemDC = memDC.GetSafeHdc();
    if (hMemDC == NULL)
    {
        AfxMessageBox(_T("错误：内存DC句柄无效！"));
        // 清理当前层级资源
        memDC.SelectObject(pOldBmp);
        memBmp.Detach();
        DeleteObject(hMemBmp);
        memDC.DeleteDC();
        ReleaseDC(pScreenDC);
        return;
    }

    // Graphics对象初始化
    Graphics graphics(hMemDC);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.Clear(Color(255, 255, 255)); // 白色背景

    // 绘制所有图形（空指针检查）
    for (auto shape : g_shapes)
    {
        if (shape != nullptr)
            shape->Draw(&graphics);
    }

    // 保存BMP文件
    // 计算位图数据大小（4字节对齐）
    DWORD dwBmpDataSize = ((width * 24 + 31) / 32) * 4 * height;

    // BMP文件头初始化
    BITMAPFILEHEADER bmfHeader = { 0 };
    bmfHeader.bfType = 0x4D42; // "BM"
    bmfHeader.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + dwBmpDataSize;
    bmfHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

    // CFile对象初始化
    CFile file;
    if (!file.Open(savePath, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary))
    {
        AfxMessageBox(_T("错误：无法打开保存文件！"));
        // 清理资源
        memDC.SelectObject(pOldBmp);
        memBmp.Detach();
        DeleteObject(hMemBmp);
        memDC.DeleteDC();
        ReleaseDC(pScreenDC);
        return;
    }

    // 写入文件
    file.Write(&bmfHeader, sizeof(BITMAPFILEHEADER));
    file.Write(&bmpInfo.bmiHeader, sizeof(BITMAPINFOHEADER));
    file.Write(pBmpData, dwBmpDataSize);
    file.Close();

    // 最终资源清理
    memDC.SelectObject(pOldBmp);
    memBmp.Detach();       // 解除MFC关联
    DeleteObject(hMemBmp); // 删除位图
    memDC.DeleteDC();      // 删除内存DC
    ReleaseDC(pScreenDC);  // 释放屏幕DC

    AfxMessageBox(_T("BMP图片保存成功！"));
}


// 消息映射
BEGIN_MESSAGE_MAP(CShapeDrawSystemView, CView)
    ON_COMMAND(ID_ADD_LINE, &CShapeDrawSystemView::OnAddLine)
    ON_COMMAND(ID_ADD_RECTANGLE, &CShapeDrawSystemView::OnAddRectangle)
    ON_COMMAND(ID_ADD_CIRCLE, &CShapeDrawSystemView::OnAddCircle)
    ON_COMMAND(ID_ADD_TRIANGLE, &CShapeDrawSystemView::OnAddTriangle)  
    ON_COMMAND(ID_ADD_ELLIPSE, &CShapeDrawSystemView::OnAddEllipse)    
    ON_COMMAND(ID_32783, &CShapeDrawSystemView::OnAddPolygon)
    ON_COMMAND(ID_32781, &CShapeDrawSystemView::OnSetColor)          
    ON_COMMAND(ID_32780, &CShapeDrawSystemView::OnSetPenSize)       
    ON_COMMAND(ID_32785, &CShapeDrawSystemView::OnClearAllShapes)
    ON_COMMAND(ID_FILE_OPEN, &CShapeDrawSystemView::OnFileOpen)
    ON_COMMAND(ID_FILE_SAVE_AS, &CShapeDrawSystemView::OnFileSaveAs)
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_COMMAND(ID_32784, &CShapeDrawSystemView::OnSetEraser)
    ON_COMMAND(ID_32786, &CShapeDrawSystemView::OnAddPolyline)
END_MESSAGE_MAP()

