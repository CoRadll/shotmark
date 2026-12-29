#include "shotmark/core/selection.hpp"

#include <algorithm>
#include <cmath>
namespace shotmark::core 
{
    Rect normalizeRect(Point a, Point b)
    {
        int top = std::min(a.y, b.y);
        int left = std::min(a.x, b.x);
        int right = std::max(a.x, b.x) + 1;
        int bottom = std::max(a.y, b.y) + 1;
        return Rect{left, top, right ,bottom};
    }

    Rect clampRect(const Rect& r, int screenWidth, int screenHeight)
    {
        int left = std::clamp(r.left, 0, screenWidth);
        int right = std::clamp(r.right, 0, screenWidth);
        int top = std::clamp(r.top, 0, screenHeight);
        int bottom = std::clamp(r.bottom, 0, screenHeight);
        return Rect{left, top, right, bottom};
    }

    bool isValidSelection(const Rect& r)
    {
        return (r.right - r.left) >= kMinSelectionSize && (r.bottom - r.top) >= kMinSelectionSize;
    }
    
    HitTarget hitTestSelection(const Rect& r, Point p, int tolerance)
    {
        auto near = [tolerance](int a, int b) { return std::abs(a - b) <= tolerance; };

        // 在选区外扩 tolerance 之后的范围之外：直接判外部。
        if(p.x < r.left - tolerance || p.x > r.right + tolerance ||
           p.y < r.top - tolerance || p.y > r.bottom + tolerance)
            return HitTarget::None;

        // 四角优先于四条边。
        if(near(p.x, r.left) && near(p.y, r.top))
            return HitTarget::TopLeft;
        if(near(p.x, r.right) && near(p.y, r.top))
            return HitTarget::TopRight;
        if(near(p.x, r.left) && near(p.y, r.bottom))
            return HitTarget::BottomLeft;
        if(near(p.x, r.right) && near(p.y, r.bottom))
            return HitTarget::BottomRight;

        // 四条边。
        if(near(p.y, r.top) && p.x >= r.left && p.x <= r.right)
            return HitTarget::Top;
        if(near(p.y, r.bottom) && p.x >= r.left && p.x <= r.right)
            return HitTarget::Bottom;
        if(near(p.x, r.left) && p.y >= r.top && p.y <= r.bottom)
            return HitTarget::Left;
        if(near(p.x, r.right) && p.y >= r.top && p.y <= r.bottom)
            return HitTarget::Right;

        // 内部按半开区间判，落在边上的点已在上一步命中手柄。
        if(p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom)
            return HitTarget::Inside;

        return HitTarget::None;
    }

    Rect moveSelection(const Rect& r, int dx, int dy, int screenWidth, int screenHeight)
    {
        int left, right, top,bottom;
        int width = r.right - r.left;
        int heigh = r.bottom - r.top;
        if(r.left + dx < 0)
        {
            left = 0;
            right = width;
        }
        else if(r.right + dx > screenWidth)
        {
            right = screenWidth;
            left = screenWidth - width;
        }
        else
        {
            left = r.left + dx;
            right = r.right + dx;
        }

        if(r.top + dy < 0)
        {
            top = 0;
            bottom = heigh;
        }
        else if(r.bottom + dy > screenHeight)
        {
            bottom = screenHeight;
            top = screenHeight - heigh;
        }
        else
        {
            top = r.top + dy;
            bottom = r.bottom + dy;
        }
        return Rect{left, top, right, bottom};
    }

    Rect resizeSelection(const Rect& r, HitTarget handle, Point p, int screenWidth, int screenHeight)
    {
        int left = r.left;
        int top = r.top;
        int right = r.right;
        int bottom = r.bottom;

        switch(handle)
        {
        case HitTarget::None:
        case HitTarget::Inside:
            return r;
        case HitTarget::Left:
            left = std::clamp(p.x, 0, r.right - kMinSelectionSize);
            break;
        case HitTarget::Right:
            right = std::clamp(p.x + 1, r.left + kMinSelectionSize, screenWidth);
            break;
        case HitTarget::Top:
            top = std::clamp(p.y, 0, r.bottom - kMinSelectionSize);
            break;
        case HitTarget::Bottom:
            bottom = std::clamp(p.y + 1, r.top + kMinSelectionSize, screenHeight);
            break;
        case HitTarget::TopLeft:
            left = std::clamp(p.x, 0, r.right - kMinSelectionSize);
            top = std::clamp(p.y, 0, r.bottom - kMinSelectionSize);
            break;
        case HitTarget::TopRight:
            right = std::clamp(p.x + 1, r.left + kMinSelectionSize, screenWidth);
            top = std::clamp(p.y, 0, r.bottom - kMinSelectionSize);
            break;
        case HitTarget::BottomLeft:
            left = std::clamp(p.x, 0, r.right - kMinSelectionSize);
            bottom = std::clamp(p.y + 1, r.top + kMinSelectionSize, screenHeight);
            break;
        case HitTarget::BottomRight:
            right = std::clamp(p.x + 1, r.left + kMinSelectionSize, screenWidth);
            bottom = std::clamp(p.y + 1, r.top + kMinSelectionSize, screenHeight);
            break;
        }

        return Rect{left, top, right, bottom};
    }
}  // namespace shotmark::core
