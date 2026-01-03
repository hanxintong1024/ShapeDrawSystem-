
// ShapeDrawSystemView.h: CShapeDrawSystemView 类的接口
//

#pragma once
#include <afxwin.h>
#include <vector>
using namespace Gdiplus;

class Shape;  // 前向声明Shape类

class CShapeDrawSystemView : public CView {

protected:
    DECLARE_DYNCREATE(CShapeDrawSystemView)

public:
    CShapeDrawSystemView();
    virtual ~CShapeDrawSystemView();
    virtual void OnDraw(CDC* pDC);
    DECLARE_MESSAGE_MAP()


    //图形枚举
    enum class DrawType
    {
        None, Line, RectangleShape, Triangle, EllipseShape, Circle, Polygon, myLoadImage, Eraser, Polyline
    } m_DrawType;


    int m_PenSize;                         //线形
    COLORREF m_PenColor;                   //颜色
    CPoint m_PointBegin, m_PointEnd;       //起始点终止点
    bool m_isDrawing = false;              //标记是否正在绘制
    int m_circleLastRadius = 0;            //圆预览半径，初始为0



    // 菜单命令
    afx_msg void OnAddLine();
    afx_msg void OnAddRectangle();
    afx_msg void OnAddCircle();
    afx_msg void OnAddTriangle();
    afx_msg void OnAddEllipse();
    afx_msg void OnAddPolygon();
    afx_msg void OnSetColor();
    afx_msg void OnSetPenSize(); 
    afx_msg void OnClearAllShapes();
    afx_msg void OnFileOpen();
    afx_msg void OnFileSaveAs();
    afx_msg void OnSetEraser();
    afx_msg void OnAddPolyline();

    // 鼠标交互
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnRButtonDown(UINT nFlags, CPoint point);

    //其他函数声明
    void CShapeDrawSystemView::FinishTriangleDrawing();            

private:

    // 多折线绘制相关
    bool m_isDrawingPolyline;          // 多折线绘制状态
    std::vector<CPoint> m_polylinePoints; // 多折线顶点集合
    CPoint m_polylineLastPoint;        // 多折线预览点

    // 三角形绘制相关
    bool m_isDrawingTriangle;                    // 是否正在绘制三角形
    std::vector<CPoint> m_trianglePoints;        // 三角形顶点（固定3个）
    CPoint m_triangleLastPoint;                  // 三角形最后一个顶点（预览用）

    // 多边形绘制相关
    bool m_isDrawingPolygon;                     // 是否正在绘制多边形
    std::vector<CPoint> m_polygonPoints;         // 多边形顶点集合
    CPoint m_polygonLastPoint;                   // 多边形最后一个顶点（预览用）

    // 移动功能变量
    bool m_isDraggingShape = false;
    Shape* m_draggedShape = nullptr;
    CPoint m_dragStartPoint;
    PointF m_shapeStartPos;

};

