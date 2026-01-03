#pragma once
#include <vector>
#include <stdexcept>
#include <Gdiplus.h>
#include <afxwin.h>
#include <cmath> 
using namespace Gdiplus;

// 抽象基类：所有图形的父类
class Shape {
protected:
    CString m_name;               // 图形名称
    Color m_color;                // 颜色
    DashStyle m_lineStyle;        // 线型（统一命名，移除冗余的m_dashStyle）
    PointF m_pos;                 // 基准位置（用于移动）
    float m_penWidth;             // 笔宽（核心成员）

public:
    // 统一构造函数：包含笔宽参数（唯一构造函数，避免歧义）
    Shape(CString name, Color color, DashStyle lineStyle, PointF pos, float penWidth)
        : m_name(name), m_color(color), m_lineStyle(lineStyle), m_pos(pos), m_penWidth(penWidth) {
    }

    virtual ~Shape() = default;

    // 纯虚函数（子类必须实现）
    virtual void Draw(Graphics* g) = 0;               // 绘制图形
    virtual double Length() = 0;                     // 长度/周长
    virtual void Move(PointF offset) = 0;             // 偏移移动
    virtual void MoveTo(PointF newPos) = 0;           // 移动到指定位置
    virtual CString GetInfo() = 0;                   // 获取图形信息
    virtual bool HitTest(const PointF& point) = 0;    //命中检测

    // 公共接口
    void SetColor(Color color) { m_color = color; }
    void SetLineStyle(DashStyle style) { m_lineStyle = style; }
    void SetPenWidth(float width) { m_penWidth = width; } // 设置笔宽
    CString GetName() const { return m_name; }
    PointF GetPos() const { return m_pos; }
    float GetPenWidth() const { return m_penWidth; }     // 获取笔宽
};

// 线型图形抽象子类（线段、折线等）
class LineShape : public Shape {
protected:
    std::vector<PointF> m_points;  // 顶点集合
public:
    // 构造函数：新增笔宽参数，传递到基类
    LineShape(CString name, Color color, DashStyle lineStyle, PointF pos, std::vector<PointF> points, float penWidth)
        : Shape(name, color, lineStyle, pos, penWidth), m_points(points) {
    }
    virtual int GetVertexCount() = 0;  // 顶点数量

    //声明HitTest纯虚函数
    virtual bool HitTest(const PointF& point) override = 0;

};

// 区域图形抽象子类（三角形、矩形、圆等）
class AreaShape : public Shape {
public:
    // 构造函数：新增笔宽参数，传递到基类
    AreaShape(CString name, Color color, DashStyle lineStyle, PointF pos, float penWidth)
        : Shape(name, color, lineStyle, pos, penWidth) {
    }
    virtual double Area() = 0;  // 面积

    //声明HitTest纯虚函数
    virtual bool HitTest(const PointF& point) override = 0;

};

// 具体图形：线段
class Line : public LineShape {
private:
    static int s_count;  // 线段总数
public:
    // 构造函数：新增笔宽参数，传递到LineShape父类
    Line(CString name, Color color, DashStyle lineStyle, PointF p1, PointF p2, float penWidth)
        : LineShape(name, color, lineStyle, p1, { p1, p2 }, penWidth) {
        s_count++;
    }
    ~Line() { s_count--; }

    void Draw(Graphics* g) override {
        // 使用成员变量m_penWidth创建Pen，替代硬编码的2
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        g->DrawLine(&pen, m_points[0], m_points[1]);
    }

    double Length() override {
        PointF p1 = m_points[0], p2 = m_points[1];
        return sqrt(pow(p2.X - p1.X, 2) + pow(p2.Y - p1.Y, 2));
    }

    void Move(PointF offset) override {
        for (auto& p : m_points) { p.X += offset.X; p.Y += offset.Y; }
        m_pos = m_points[0];
    }

    void MoveTo(PointF newPos) override {
        PointF offset = { newPos.X - m_pos.X, newPos.Y - m_pos.Y };
        Move(offset);
    }

    // 线段命中检测（点到线段的距离小于容错值则命中）
    bool HitTest(const PointF& point) override {
        // 计算点到线段的垂直距离
        const PointF& p1 = m_points[0];
        const PointF& p2 = m_points[1];

        // 向量计算
        float dx = p2.X - p1.X;
        float dy = p2.Y - p1.Y;
        float t = ((point.X - p1.X) * dx + (point.Y - p1.Y) * dy) / (dx * dx + dy * dy);
        t = max(0.0f, min(1.0f, t)); // 限制t在[0,1]范围内（线段上的投影点）

        // 投影点坐标
        PointF proj(p1.X + t * dx, p1.Y + t * dy);
        // 计算点到投影点的距离（容错值=5像素，适配不同笔宽）
        float dist = sqrt(pow(point.X - proj.X, 2) + pow(point.Y - proj.Y, 2));

        return dist < (5.0f + m_penWidth / 2); // 笔宽越大，容错范围越大
    }


    int GetVertexCount() override { return 2; }

    CString GetInfo() override {
        CString info;
        info.Format(_T("线段：长度=%.2f，顶点数=%d，笔宽=%.1f，总数=%d"),
            Length(), GetVertexCount(), m_penWidth, s_count); // 笔宽显示
        return info;
    }

    static int GetCount() { return s_count; }
};
int Line::s_count = 0;  // 静态变量初始化


class Polyline : public LineShape {
private:
    static int s_count;  // 多折线全局计数
public:
    Polyline(CString name, Color color, DashStyle lineStyle, PointF p1, std::vector<PointF> points, float penWidth)
        : LineShape(name, color, lineStyle, p1, points, penWidth) {
        if (points.size() < 2) {
            AfxMessageBox(_T("多折线至少需要2个顶点！"));
            // 抛异常终止对象创建，避免析构函数执行s_count--
            throw std::invalid_argument("Polyline requires at least 2 vertices");
        }
        s_count++; // 仅当校验通过时计数+1
    }

    // 析构函数：计数-1（仅当对象正常创建时执行）
    ~Polyline() {
        s_count--;
    }

    // 绘制
    void Draw(Graphics* g) override {
        if (g == nullptr || m_points.size() < 2) return; // 空指针/顶点不足直接返回
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        pen.SetLineJoin(LineJoinRound); 
        g->DrawLines(&pen, &m_points[0], (int)m_points.size());
    }

    // 长度计算
    double Length() override {
        double totalLen = 0.0;
        for (size_t i = 0; i < m_points.size() - 1; i++) {
            PointF p1 = m_points[i], p2 = m_points[i + 1];
            float dx = p2.X - p1.X;
            float dy = p2.Y - p1.Y;
            totalLen += sqrt(dx * dx + dy * dy);
        }
        return totalLen;
    }

    // 偏移移动
    void Move(PointF offset) override {
        for (auto& p : m_points) { p.X += offset.X; p.Y += offset.Y; }
        m_pos = m_points[0];
    }

    // 绝对移动
    void MoveTo(PointF newPos) override {
        PointF offset = { newPos.X - m_pos.X, newPos.Y - m_pos.Y };
        Move(offset);
    }

    // 命中检测
    bool HitTest(const PointF& point) override {
        for (size_t i = 0; i < m_points.size() - 1; i++) {
            const PointF& p1 = m_points[i], p2 = m_points[i + 1];
            float dx = p2.X - p1.X;
            float dy = p2.Y - p1.Y;

            // 检测零长度线段，避免除零
            float lenSq = dx * dx + dy * dy;
            if (lenSq < 1e-6) continue; // 线段长度接近0，跳过

            // 正常计算投影点
            float t = ((point.X - p1.X) * dx + (point.Y - p1.Y) * dy) / lenSq;
            t = max(0.0f, min(1.0f, t));
            PointF proj(p1.X + t * dx, p1.Y + t * dy);
            float distSq = (point.X - proj.X) * (point.X - proj.X) + (point.Y - proj.Y) * (point.Y - proj.Y);

            // 优化：用距离平方比较（避免sqrt，提升效率）
            float tolerance = 5.0f + m_penWidth / 2;
            if (distSq < tolerance * tolerance) return true;
        }
        return false;
    }

    // 顶点数量
    int GetVertexCount() override { return (int)m_points.size(); }

    // 信息展示
    CString GetInfo() override {
        CString info;
        info.Format(_T("多折线：总长度=%.2f，顶点数=%d，笔宽=%.1f，总数=%d"),
            Length(), GetVertexCount(), m_penWidth, s_count);
        return info;
    }

    // 静态方法：获取全局计数
    static int GetCount() { return s_count; }
};

// 静态变量初始化
int Polyline::s_count = 0;




// 具体图形：矩形
class RectangleShape : public AreaShape {
private:
    float m_width, m_height;
    static int s_count;
public:
    // 构造函数：新增笔宽参数，传递到AreaShape父类
    RectangleShape(CString name, Color color, DashStyle lineStyle, PointF pos, float width, float height, float penWidth)
        : AreaShape(name, color, lineStyle, pos, penWidth), m_width(width), m_height(height) {
        s_count++;
    }
    ~RectangleShape() { s_count--; }

    void Draw(Graphics* g) override {
        // 使用成员变量m_penWidth创建Pen，替代硬编码的2
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        g->DrawRectangle(&pen, m_pos.X, m_pos.Y, m_width, m_height);
    }

    double Length() override { return 2 * (m_width + m_height); }  // 周长
    double Area() override { return m_width * m_height; }

    void Move(PointF offset) override {
        m_pos.X += offset.X;
        m_pos.Y += offset.Y;
    }

    void MoveTo(PointF newPos) override { m_pos = newPos; }


    // 矩形命中检测（点在矩形范围内则命中）
    bool HitTest(const PointF& point) override {
        // 构建矩形的边界框（基于基准点+宽高）
        float left = m_pos.X;
        float top = m_pos.Y;
        float right = m_pos.X + m_width;
        float bottom = m_pos.Y + m_height;

        // 处理宽/高为负数的情况（绘制时鼠标从右下往左上拖）
        if (m_width < 0) { left = m_pos.X + m_width; right = m_pos.X; }
        if (m_height < 0) { top = m_pos.Y + m_height; bottom = m_pos.Y; }

        // 点在矩形范围内则命中
        return (point.X >= left - 2 && point.X <= right + 2 &&
            point.Y >= top - 2 && point.Y <= bottom + 2); // 2像素容错
    }

    CString GetInfo() override {
        CString info;
        info.Format(_T("矩形：周长=%.2f，面积=%.2f，笔宽=%.1f，总数=%d"),
            Length(), Area(), m_penWidth, s_count); // 新增笔宽显示
        return info;
    }

    static int GetCount() { return s_count; }
};
int RectangleShape::s_count = 0;

// 三角形（区域图形）
class Triangle : public AreaShape {
private:
    std::vector<PointF> m_points;  // 三个顶点
    static int s_count;
public:
    // 构造函数：新增笔宽参数，传递到AreaShape父类
    Triangle(CString name, Color color, DashStyle lineStyle, PointF p1, PointF p2, PointF p3, float penWidth)
        : AreaShape(name, color, lineStyle, p1, penWidth), m_points({ p1, p2, p3 }) {
        s_count++;
    }
    ~Triangle() { s_count--; }

    void Draw(Graphics* g) override {
        // 使用成员变量m_penWidth创建Pen，替代硬编码的2
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        g->DrawPolygon(&pen, m_points.data(), 3);
    }

    // 周长（三边之和）
    double Length() override {
        double len1 = sqrt(pow(m_points[1].X - m_points[0].X, 2) + pow(m_points[1].Y - m_points[0].Y, 2));
        double len2 = sqrt(pow(m_points[2].X - m_points[1].X, 2) + pow(m_points[2].Y - m_points[1].Y, 2));
        double len3 = sqrt(pow(m_points[0].X - m_points[2].X, 2) + pow(m_points[0].Y - m_points[2].Y, 2));
        return len1 + len2 + len3;
    }

    // 面积（海伦公式）
    double Area() override {
        double a = sqrt(pow(m_points[1].X - m_points[0].X, 2) + pow(m_points[1].Y - m_points[0].Y, 2));
        double b = sqrt(pow(m_points[2].X - m_points[1].X, 2) + pow(m_points[2].Y - m_points[1].Y, 2));
        double c = sqrt(pow(m_points[0].X - m_points[2].X, 2) + pow(m_points[0].Y - m_points[2].Y, 2));
        double p = (a + b + c) / 2;
        return sqrt(p * (p - a) * (p - b) * (p - c));
    }

    void Move(PointF offset) override {
        for (auto& p : m_points) { p.X += offset.X; p.Y += offset.Y; }
        m_pos = m_points[0];
    }

    void MoveTo(PointF newPos) override {
        PointF offset = { newPos.X - m_pos.X, newPos.Y - m_pos.Y };
        Move(offset);
    }

    // 三角形命中检测（点在三角形内部则命中）
    bool HitTest(const PointF& point) override {
        const PointF& A = m_points[0];
        const PointF& B = m_points[1];
        const PointF& C = m_points[2];

        // 向量叉乘判断点是否在三角形内部（重心法）
        auto cross = [](const PointF& p0, const PointF& p1, const PointF& p2) {
            return (p1.X - p0.X) * (p2.Y - p0.Y) - (p1.Y - p0.Y) * (p2.X - p0.X);
            };

        float c1 = cross(A, B, point);
        float c2 = cross(B, C, point);
        float c3 = cross(C, A, point);

        // 所有叉乘结果同号（都正或都负）则点在内部
        bool hasNeg = (c1 < 0) || (c2 < 0) || (c3 < 0);
        bool hasPos = (c1 > 0) || (c2 > 0) || (c3 > 0);
        return !(hasNeg && hasPos);
    }


    CString GetInfo() override {
        CString info;
        info.Format(_T("三角形：周长=%.2f，面积=%.2f，笔宽=%.1f，总数=%d"),
            Length(), Area(), m_penWidth, s_count);
        return info;
    }

    static int GetCount() { return s_count; }
};
int Triangle::s_count = 0;

// 椭圆（区域图形）
class EllipseShape : public AreaShape {
private:
    float m_width, m_height;  // 长轴、短轴
    static int s_count;
public:
    // 构造函数：新增笔宽参数，传递到AreaShape父类
    EllipseShape(CString name, Color color, DashStyle lineStyle, PointF center, float width, float height, float penWidth)
        : AreaShape(name, color, lineStyle, center, penWidth), m_width(width), m_height(height) {
        s_count++;
    }
    ~EllipseShape() { s_count--; }

    void Draw(Graphics* g) override {
        // 使用成员变量m_penWidth创建Pen，替代硬编码的2
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        g->DrawEllipse(&pen, m_pos.X - m_width / 2, m_pos.Y - m_height / 2, m_width, m_height);
    }

    // 周长（近似公式）
    double Length() override {
        return 3.14159 * (3 * (m_width + m_height) - sqrt((3 * m_width + m_height) * (m_width + 3 * m_height)));
    }

    // 面积
    double Area() override {
        return 3.14159 * (m_width / 2) * (m_height / 2);
    }

    void Move(PointF offset) override {
        m_pos.X += offset.X;
        m_pos.Y += offset.Y;
    }

    void MoveTo(PointF newPos) override { m_pos = newPos; }

    // 椭圆命中检测（点在椭圆范围内则命中）
    bool HitTest(const PointF& point) override {
        // 椭圆公式：((x - cx)/a)^2 + ((y - cy)/b)^2 <= 1
        float cx = m_pos.X;          // 椭圆中心X
        float cy = m_pos.Y;          // 椭圆中心Y
        float a = m_width / 2;       // 半长轴
        float b = m_height / 2;      // 半短轴

        // 避免除零错误
        if (a == 0 || b == 0) return false;

        // 归一化坐标后计算
        float xNorm = (point.X - cx) / a;
        float yNorm = (point.Y - cy) / b;
        float val = xNorm * xNorm + yNorm * yNorm;

        // 容错：1.1倍范围（适配笔宽）
        return val <= (1.1f + m_penWidth / 20);
    }

    CString GetInfo() override {
        CString info;
        info.Format(_T("椭圆：周长=%.2f，面积=%.2f，笔宽=%.1f，总数=%d"),
            Length(), Area(), m_penWidth, s_count); // 新增笔宽显示
        return info;
    }

    static int GetCount() { return s_count; }
};
int EllipseShape::s_count = 0;

// 具体图形：圆
class Circle : public AreaShape {
private:
    float m_radius;
    static int s_count;
public:
    // 构造函数：新增笔宽参数，传递到AreaShape父类
    Circle(CString name, Color color, DashStyle lineStyle, PointF center, float radius, float penWidth)
        : AreaShape(name, color, lineStyle, center, penWidth), m_radius(radius) {
        s_count++;
    }
    ~Circle() { s_count--; }

    void Draw(Graphics* g) override {
        // 使用成员变量m_penWidth创建Pen，替代硬编码的2
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle);
        g->DrawEllipse(&pen, m_pos.X - m_radius, m_pos.Y - m_radius,
            2 * m_radius, 2 * m_radius);
    }

    double Length() override { return 2 * 3.14159 * m_radius; }  // 周长
    double Area() override { return 3.14159 * m_radius * m_radius; }

    void Move(PointF offset) override {
        m_pos.X += offset.X;
        m_pos.Y += offset.Y;
    }

    void MoveTo(PointF newPos) override { m_pos = newPos; }

    // 圆形命中检测（点到圆心的距离<=半径+容错则命中）
    bool HitTest(const PointF& point) override {
        // 计算点到圆心的距离
        float dx = point.X - m_pos.X;
        float dy = point.Y - m_pos.Y;
        float dist = sqrt(dx * dx + dy * dy);

        // 容错：半径+笔宽/2 + 2像素
        return dist <= (m_radius + m_penWidth / 2 + 2);
    }




    CString GetInfo() override {
        CString info;
        info.Format(_T("圆：周长=%.2f，面积=%.2f，笔宽=%.1f，总数=%d"),
            Length(), Area(), m_penWidth, s_count); // 新增笔宽显示
        return info;
    }

    static int GetCount() { return s_count; }
};
int Circle::s_count = 0;




// PolygonShape 类（完整实现所有纯虚函数）
class PolygonShape : public Shape {
private:
    std::vector<PointF> m_points;

public:
    // 构造函数（严格匹配基类参数顺序/类型）
    PolygonShape(CString name, Color color, DashStyle lineStyle, PointF pos,
        std::vector<PointF> points, float penWidth)
        : Shape(name, color, lineStyle, pos, penWidth), m_points(points) {
    }

    // 1. 实现 Draw()
    void Draw(Graphics* g) override {
        if (m_points.size() < 3) return;
        Pen pen(m_color, m_penWidth);
        pen.SetDashStyle(m_lineStyle); // 注意：是 m_lineStyle 不是 m_style
        g->DrawPolygon(&pen, &m_points[0], (int)m_points.size());
    }

    // 2. 实现 Length()（周长计算）
    double Length() override {
        double perimeter = 0.0;
        int n = (int)m_points.size();
        if (n < 3) return perimeter;

        for (int i = 0; i < n; ++i) {
            int j = (i + 1) % n;
            float dx = m_points[j].X - m_points[i].X;
            float dy = m_points[j].Y - m_points[i].Y;
            perimeter += sqrt(dx * dx + dy * dy);
        }
        return perimeter;
    }

    // 3. 实现 Move()（相对移动）
    void Move(PointF offset) override {
        m_pos.X += offset.X;
        m_pos.Y += offset.Y;
        for (auto& p : m_points) {
            p.X += offset.X;
            p.Y += offset.Y;
        }
    }

    // 4. 实现 MoveTo()（绝对移动）
    void MoveTo(PointF newPos) override {
        PointF offset = { newPos.X - m_pos.X, newPos.Y - m_pos.Y };
        Move(offset);
    }


    // 新增：多边形命中检测（射线法判断点是否在内部）
    bool HitTest(const PointF& point) override {
        if (m_points.size() < 3) return false;

        bool isInside = false;
        int n = (int)m_points.size();
        for (int i = 0, j = n - 1; i < n; j = i++) {
            const PointF& pi = m_points[i];
            const PointF& pj = m_points[j];

            // 检查点是否在边的Y范围内，且射线与边相交
            if (((pi.Y > point.Y) != (pj.Y > point.Y)) &&
                (point.X < (pj.X - pi.X) * (point.Y - pi.Y) / (pj.Y - pi.Y) + pi.X)) {
                isInside = !isInside;
            }
        }
        return isInside;
    }






    // 5. 实现 GetInfo()（信息获取）
    CString GetInfo() override {
        CString info;
        double len = Length();
        info.Format(_T("多边形：顶点数=%d，笔宽=%.1f，位置(%.0f,%.0f)，周长=%.2f"),
            (int)m_points.size(), m_penWidth, m_pos.X, m_pos.Y, len);
        return info;
    }
};


// ===================== 新增：ImageShape 类 =====================
class ImageShape : public Shape {
private:
    CString m_imagePath;    // 图片文件路径
    int m_width;            // 图片宽度
    int m_height;           // 图片高度
    Image* m_pImage;        // GDI+图片对象（核心）
    static int s_count;     // 图片计数

public:
    // 重载构造函数1：适配你的5参数调用（核心修改）
    ImageShape(CString name, PointF pos, CString imagePath, int width, int height)
        // 调用基类构造函数，传入默认值（颜色/线型/笔宽不影响图片显示）
        : Shape(name, Color(0, 0, 0), DashStyleSolid, pos, 1.0f),
        m_imagePath(imagePath), m_width(width), m_height(height), m_pImage(nullptr) {
        // 加载图片（GDI+方式，兼容BMP）
        m_pImage = Image::FromFile((WCHAR*)(LPCTSTR)imagePath);
        s_count++;
    }

    // 重载构造函数2：完整参数版本（保留扩展能力）
    ImageShape(CString name, Color color, DashStyle lineStyle, PointF pos,
        CString imagePath, int width, int height, float penWidth)
        : Shape(name, color, lineStyle, pos, penWidth),
        m_imagePath(imagePath), m_width(width), m_height(height), m_pImage(nullptr) {
        m_pImage = Image::FromFile((WCHAR*)(LPCTSTR)imagePath);
        s_count++;
    }

    // 析构函数：释放图片资源
    ~ImageShape() override {
        if (m_pImage) {
            delete m_pImage;
            m_pImage = nullptr;
        }
        s_count--;
    }

    // 1. 实现 Draw()：绘制图片
    void Draw(Graphics* g) override {
        if (!m_pImage) return;
        // 绘制图片（从m_pos位置开始，按原始尺寸绘制）
        g->DrawImage(m_pImage, m_pos.X, m_pos.Y, (REAL)m_width, (REAL)m_height);
    }

    // 2. 实现 Length()：图片无周长，返回0
    double Length() override {
        return 0.0;
    }

    // 3. 实现 Move()：相对移动
    void Move(PointF offset) override {
        m_pos.X += offset.X;
        m_pos.Y += offset.Y;
    }

    // 4. 实现 MoveTo()：绝对移动
    void MoveTo(PointF newPos) override {
        m_pos = newPos;
    }

    // 5. 实现 HitTest()：点击检测（矩形区域）
    bool HitTest(const PointF& point) override {
        // 图片的矩形边界框
        float left = m_pos.X;
        float top = m_pos.Y;
        float right = m_pos.X + m_width;
        float bottom = m_pos.Y + m_height;

        // 2像素容错，提升点击体验
        return (point.X >= left - 2 && point.X <= right + 2 &&
            point.Y >= top - 2 && point.Y <= bottom + 2);
    }

    // 6. 实现 GetInfo()：获取图片信息
    CString GetInfo() override {
        CString info;
        info.Format(_T("图片：路径=%s，尺寸=%dx%d，笔宽=%.1f，总数=%d"),
            m_imagePath, m_width, m_height, m_penWidth, s_count);
        return info;
    }

    // 静态方法：获取图片总数
    static int GetCount() {
        return s_count;
    }

    // 辅助方法：获取图片路径
    CString GetImagePath() const {
        return m_imagePath;
    }
};

// 静态变量初始化
int ImageShape::s_count = 0;