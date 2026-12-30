#include "shotmark/core/annotation.hpp"

#include <algorithm>
#include <utility>

namespace shotmark::core {

namespace {

bool isEmptyRect(const Rect& r)
{
	return r.right <= r.left || r.bottom <= r.top;
}

}  // namespace

void AnnotationList::add(Annotation annotation)
{
	items_.push_back(std::move(annotation));
}

bool AnnotationList::undo() noexcept
{
	if (items_.empty())
		return false;
	items_.pop_back();
	return true;
}

void AnnotationList::clear() noexcept
{
	items_.clear();
}

bool AnnotationList::empty() const noexcept
{
	return items_.empty();
}

std::size_t AnnotationList::size() const noexcept
{
	return items_.size();
}

const Annotation& AnnotationList::back() const noexcept
{
	return items_.back();
}

const std::vector<Annotation>& AnnotationList::items() const noexcept
{
	return items_;
}

void AnnotationList::translateAll(int dx, int dy)
{
	if (dx == 0 && dy == 0)
		return;

	for (Annotation& a : items_) {
		switch (a.kind) {
		case AnnotationKind::Rectangle:
		case AnnotationKind::Ellipse:
		case AnnotationKind::Mosaic:
			a.rect = Rect{a.rect.left + dx, a.rect.top + dy, a.rect.right + dx, a.rect.bottom + dy};
			break;
		case AnnotationKind::Arrow:
			a.tail = Point{a.tail.x + dx, a.tail.y + dy};
			a.tip = Point{a.tip.x + dx, a.tip.y + dy};
			break;
		case AnnotationKind::Brush:
			for (Point& p : a.points) {
				p.x += dx;
				p.y += dy;
			}
			break;
		case AnnotationKind::Text:
			a.anchor = Point{a.anchor.x + dx, a.anchor.y + dy};
			break;
		}
	}
}

Rect clampRectToSelection(const Rect& r, const Rect& selection)
{
	Rect out{
		std::max(r.left, selection.left),
		std::max(r.top, selection.top),
		std::min(r.right, selection.right),
		std::min(r.bottom, selection.bottom),
	};
	if (out.right < out.left)
		out.right = out.left;
	if (out.bottom < out.top)
		out.bottom = out.top;
	return out;
}

Rect normalizeAndClampRect(Point a, Point b, const Rect& selection)
{
	return clampRectToSelection(normalizeRect(a, b), selection);
}

Point clampPointToSelection(Point p, const Rect& selection)
{
	if (isEmptyRect(selection))
		return p;
	return Point{
		std::clamp(p.x, selection.left, selection.right - 1),
		std::clamp(p.y, selection.top, selection.bottom - 1),
	};
}

std::wstring normalizeNewlines(std::wstring text)
{
	std::wstring out;
	out.reserve(text.size());
	for (std::size_t i = 0; i < text.size(); ++i) {
		const wchar_t c = text[i];
		if (c == L'\r') {
			if (i + 1 < text.size() && text[i + 1] == L'\n')
				++i;
			out.push_back(L'\n');
		} else {
			out.push_back(c);
		}
	}
	return out;
}

}  // namespace shotmark::core
