#include "Shapes/AARectangle.h"

#include <algorithm>

AARectangle::AARectangle(): AARectangle(Vec2D::Zero(), Vec2D::Zero())
{

}

AARectangle::AARectangle(const Vec2D& topLeft, unsigned int width, unsigned int height)
{
	mPoints.push_back(topLeft);
	float right = (width > 0) ? (topLeft.GetX() + static_cast<float>(width) - 1.0f) : topLeft.GetX();
	float bottom = (height > 0) ? (topLeft.GetY() + static_cast<float>(height) - 1.0f) : topLeft.GetY();
	mPoints.push_back(Vec2D(right, bottom));
}

AARectangle::AARectangle(const Vec2D& topLeft, const Vec2D& bottomRight)
{
	mPoints.push_back(topLeft);
	mPoints.push_back(bottomRight);
}

float AARectangle::GetWidth() const
{
	return GetBottomRightPoint().GetX() - GetTopLeftPoint().GetX() + 1;
}

float AARectangle::GetHeight() const
{
	return GetBottomRightPoint().GetY() - GetTopLeftPoint().GetY() + 1;
}

void AARectangle::MoveTo(const Vec2D& position)
{
	float width = GetWidth();
	float height = GetHeight();

	SetTopLeftPoint(position);
	SetBottomRightPoint(Vec2D(position.GetX() + width - 1, position.GetY() + height - 1));
}

Vec2D AARectangle::GetCenterPoint() const
{
	return Vec2D(GetTopLeftPoint().GetX() + GetWidth() / 2.f, GetTopLeftPoint().GetY() + GetHeight() / 2.f);
}

bool AARectangle::Intersects(const AARectangle& otherRect) const
{


	return !(
		otherRect.GetBottomRightPoint().GetX() < GetTopLeftPoint().GetX() ||
		otherRect.GetTopLeftPoint().GetX() > GetBottomRightPoint().GetX() ||
		otherRect.GetBottomRightPoint().GetY() < GetTopLeftPoint().GetY() ||
		otherRect.GetTopLeftPoint().GetY() > GetBottomRightPoint().GetY()
		);
}

bool AARectangle::ContainsPoint(const Vec2D& point) const
{
	bool withinX = point.GetX() >= GetTopLeftPoint().GetX() && point.GetX() <= GetBottomRightPoint().GetX();
	bool withinY = point.GetY() <= GetTopLeftPoint().GetY() && point.GetY() >= GetBottomRightPoint().GetY();

	return withinX && withinY;
}

AARectangle AARectangle::Inset(const AARectangle& rect, const Vec2D& insets)
{
	float newWidth = std::max(0.0f, rect.GetWidth() - 2.0f * insets.GetX());
	float newHeight = std::max(0.0f, rect.GetHeight() - 2.0f * insets.GetY());
	return AARectangle(rect.GetTopLeftPoint() + insets, static_cast<unsigned int>(newWidth), static_cast<unsigned int>(newHeight));
}

std::vector<Vec2D> AARectangle::GetPoints() const
{
	std::vector<Vec2D> points;

	points.push_back(mPoints[0]);
	points.push_back(Vec2D(mPoints[1].GetX(), mPoints[0].GetY()));
	points.push_back(mPoints[1]);
	points.push_back(Vec2D(mPoints[0].GetX(), mPoints[1].GetY()));

	return points;
}
