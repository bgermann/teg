/* Tenes Empanadas Graciela
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; only version 2 of the License
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111-1307, USA.
 */

/**
 * @file tegcanvas.cpp
 * Canvas abstraction layer using GtkDrawingArea and Cairo
 * Replacement for GooCanvas functionality
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "tegcanvas.h"
#include <algorithm>
#include <cstring>
#include <cmath>

namespace teg::client::callbacks
{

// Color parsing helper
bool parse_color(const char* color_str, GdkRGBA* rgba)
{
	if (!color_str || !rgba) {
		return false;
	}

	// Handle "none" as fully transparent
	if (strcmp(color_str, "none") == 0) {
		rgba->red = rgba->green = rgba->blue = 0.0;
		rgba->alpha = 0.0;
		return true;
	}

	return gdk_rgba_parse(rgba, color_str);
}

//------------------------------------------------------------------------------
// TegCanvasItem implementation
//------------------------------------------------------------------------------

TegCanvasItem::TegCanvasItem(TegCanvas* canvas)
    : canvas_(canvas)
{
}

TegCanvasItem::~TegCanvasItem()
{
}

void TegCanvasItem::set_visible(bool visible)
{
	if (visible_ != visible) {
		visible_ = visible;
		request_redraw();
	}
}

void TegCanvasItem::set_position(double x, double y)
{
	x_ = x;
	y_ = y;
	request_redraw();
}

bool TegCanvasItem::contains_point(double x, double y) const
{
	return false;
}

void TegCanvasItem::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	x1 = x_;
	y1 = y_;
	x2 = x_;
	y2 = y_;
}

void TegCanvasItem::request_redraw()
{
	if (canvas_) {
		canvas_->queue_draw();
	}
}

void TegCanvasItem::raise_to_top()
{
	if (parent_) {
		auto* group = dynamic_cast<TegCanvasGroup*>(parent_);
		if (group) {
			auto& children = const_cast<std::vector<TegCanvasItem*>&>(group->get_children());
			auto it = std::find(children.begin(), children.end(), this);
			if (it != children.end()) {
				children.erase(it);
				children.push_back(this);
				request_redraw();
			}
		}
	}
}

void TegCanvasItem::lower_to_bottom()
{
	if (parent_) {
		auto* group = dynamic_cast<TegCanvasGroup*>(parent_);
		if (group) {
			auto& children = const_cast<std::vector<TegCanvasItem*>&>(group->get_children());
			auto it = std::find(children.begin(), children.end(), this);
			if (it != children.end()) {
				children.erase(it);
				children.insert(children.begin(), this);
				request_redraw();
			}
		}
	}
}

bool TegCanvasItem::handle_button_press(GdkEventButton* event)
{
	if (button_press_handler_) {
		return button_press_handler_(event);
	}
	return false;
}

bool TegCanvasItem::handle_button_release(GdkEventButton* event)
{
	if (button_release_handler_) {
		return button_release_handler_(event);
	}
	return false;
}

bool TegCanvasItem::handle_motion_notify(GdkEventMotion* event)
{
	if (motion_notify_handler_) {
		return motion_notify_handler_(event);
	}
	return false;
}

bool TegCanvasItem::handle_enter_notify(GdkEventCrossing* event)
{
	if (enter_notify_handler_) {
		return enter_notify_handler_(event);
	}
	return false;
}

bool TegCanvasItem::handle_leave_notify(GdkEventCrossing* event)
{
	if (leave_notify_handler_) {
		return leave_notify_handler_(event);
	}
	return false;
}

bool TegCanvasItem::handle_scroll(GdkEventScroll* event)
{
	if (scroll_handler_) {
		return scroll_handler_(event);
	}
	return false;
}

//------------------------------------------------------------------------------
// TegCanvasGroup implementation
//------------------------------------------------------------------------------

TegCanvasGroup::TegCanvasGroup(TegCanvas* canvas, double x, double y)
    : TegCanvasItem(canvas)
{
	x_ = x;
	y_ = y;
}

TegCanvasGroup::TegCanvasGroup(double x, double y)
    : TegCanvasItem(nullptr)
{
	x_ = x;
	y_ = y;
}

TegCanvasGroup::~TegCanvasGroup()
{
	clear_children();
}

void TegCanvasGroup::draw(cairo_t* cr)
{
	if (!visible_) {
		return;
	}

	cairo_save(cr);
	cairo_translate(cr, x_, y_);

	for (auto* child : children_) {
		if (child && child->is_visible()) {
			child->draw(cr);
		}
	}

	cairo_restore(cr);
}

bool TegCanvasGroup::contains_point(double x, double y) const
{
	if (!visible_) {
		return false;
	}

	// Transform point to local coordinates
	double local_x = x - x_;
	double local_y = y - y_;

	// Check children in reverse order (top to bottom)
	for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
		if (*it && (*it)->is_visible() && (*it)->contains_point(local_x, local_y)) {
			return true;
		}
	}
	return false;
}

void TegCanvasGroup::add_child(TegCanvasItem* item)
{
	if (item) {
		item->set_parent(this);
		children_.push_back(item);
		request_redraw();
	}
}

void TegCanvasGroup::remove_child(TegCanvasItem* item)
{
	auto it = std::find(children_.begin(), children_.end(), item);
	if (it != children_.end()) {
		(*it)->set_parent(nullptr);
		children_.erase(it);
		request_redraw();
	}
}

void TegCanvasGroup::clear_children()
{
	for (auto* child : children_) {
		delete child;
	}
	children_.clear();
	request_redraw();
}

void TegCanvasGroup::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	if (children_.empty()) {
		x1 = x_;
		y1 = y_;
		x2 = x_;
		y2 = y_;
		return;
	}

	x1 = y1 = 1e9;
	x2 = y2 = -1e9;

	for (auto* child : children_) {
		double cx1, cy1, cx2, cy2;
		child->get_bounds(cx1, cy1, cx2, cy2);
		x1 = std::min(x1, x_ + cx1);
		y1 = std::min(y1, y_ + cy1);
		x2 = std::max(x2, x_ + cx2);
		y2 = std::max(y2, y_ + cy2);
	}
}

void TegCanvasGroup::translate(double dx, double dy)
{
	x_ += dx;
	y_ += dy;
	request_redraw();
}

//------------------------------------------------------------------------------
// TegCanvasImage implementation
//------------------------------------------------------------------------------

TegCanvasImage::TegCanvasImage(TegCanvas* canvas, GdkPixbuf* pixbuf, double x, double y)
    : TegCanvasItem(canvas)
{
	x_ = x;
	y_ = y;
	set_pixbuf(pixbuf);
}

TegCanvasImage::TegCanvasImage(GdkPixbuf* pixbuf, double x, double y)
    : TegCanvasItem(nullptr)
{
	x_ = x;
	y_ = y;
	set_pixbuf(pixbuf);
}

TegCanvasImage::~TegCanvasImage()
{
	if (surface_) {
		cairo_surface_destroy(surface_);
	}
	if (pixbuf_) {
		g_object_unref(pixbuf_);
	}
}

void TegCanvasImage::set_pixbuf(GdkPixbuf* pixbuf)
{
	if (pixbuf_) {
		g_object_unref(pixbuf_);
	}
	if (surface_) {
		cairo_surface_destroy(surface_);
		surface_ = nullptr;
	}

	pixbuf_ = pixbuf;
	if (pixbuf_) {
		g_object_ref(pixbuf_);
		width_ = gdk_pixbuf_get_width(pixbuf_);
		height_ = gdk_pixbuf_get_height(pixbuf_);
		update_surface();
	} else {
		width_ = 0;
		height_ = 0;
	}
	request_redraw();
}

void TegCanvasImage::update_surface()
{
	if (!pixbuf_) {
		return;
	}

	if (surface_) {
		cairo_surface_destroy(surface_);
	}

	surface_ = gdk_cairo_surface_create_from_pixbuf(pixbuf_, 0, nullptr);
}

void TegCanvasImage::draw(cairo_t* cr)
{
	if (!visible_ || !surface_) {
		return;
	}

	cairo_save(cr);
	cairo_translate(cr, x_, y_);

	if (scale_to_fit_ && target_width_ > 0 && target_height_ > 0) {
		double scale_x = target_width_ / width_;
		double scale_y = target_height_ / height_;
		cairo_scale(cr, scale_x, scale_y);
	}

	if (alpha_ < 1.0) {
		cairo_set_source_surface(cr, surface_, 0, 0);
		cairo_paint_with_alpha(cr, alpha_);
	} else {
		cairo_set_source_surface(cr, surface_, 0, 0);
		cairo_paint(cr);
	}

	cairo_restore(cr);
}

void TegCanvasImage::set_scale_to_fit(bool enabled, double target_width, double target_height)
{
	scale_to_fit_ = enabled;
	target_width_ = target_width;
	target_height_ = target_height;
	request_redraw();
}

bool TegCanvasImage::contains_point(double x, double y) const
{
	if (!visible_ || !pixbuf_) {
		return false;
	}

	double local_x = x - x_;
	double local_y = y - y_;

	if (local_x < 0 || local_x >= width_ || local_y < 0 || local_y >= height_) {
		return false;
	}

	// Check alpha channel for transparency
	if (gdk_pixbuf_get_has_alpha(pixbuf_)) {
		int rowstride = gdk_pixbuf_get_rowstride(pixbuf_);
		int n_channels = gdk_pixbuf_get_n_channels(pixbuf_);
		guchar* pixels = gdk_pixbuf_get_pixels(pixbuf_);

		int px = (int)local_x;
		int py = (int)local_y;
		guchar* p = pixels + py * rowstride + px * n_channels;

		// Alpha is the 4th channel (index 3)
		if (n_channels == 4 && p[3] == 0) {
			return false;
		}
	}

	return true;
}

void TegCanvasImage::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	x1 = x_;
	y1 = y_;
	x2 = x_ + width_;
	y2 = y_ + height_;
}

//------------------------------------------------------------------------------
// TegCanvasRect implementation
//------------------------------------------------------------------------------

TegCanvasRect::TegCanvasRect(TegCanvas* canvas, double x, double y, double width, double height)
    : TegCanvasItem(canvas), width_(width), height_(height)
{
	x_ = x;
	y_ = y;
}

TegCanvasRect::TegCanvasRect(double x, double y, double width, double height,
                             const char* fill_color, const char* stroke_color)
    : TegCanvasItem(nullptr), width_(width), height_(height)
{
	x_ = x;
	y_ = y;
	if (fill_color) {
		set_fill_color(fill_color);
	}
	if (stroke_color) {
		set_stroke_color(stroke_color);
	}
}

void TegCanvasRect::set_fill_color(const char* color)
{
	if (color && strcmp(color, "none") == 0) {
		has_fill_ = false;
	} else {
		has_fill_ = parse_color(color, &fill_color_);
	}
	request_redraw();
}

void TegCanvasRect::set_stroke_color(const char* color)
{
	if (color && strcmp(color, "none") == 0) {
		has_stroke_ = false;
	} else {
		has_stroke_ = parse_color(color, &stroke_color_);
	}
	request_redraw();
}

void TegCanvasRect::draw(cairo_t* cr)
{
	if (!visible_) {
		return;
	}

	cairo_save(cr);

	cairo_rectangle(cr, x_, y_, width_, height_);

	if (has_fill_) {
		gdk_cairo_set_source_rgba(cr, &fill_color_);
		if (has_stroke_) {
			cairo_fill_preserve(cr);
		} else {
			cairo_fill(cr);
		}
	}

	if (has_stroke_) {
		cairo_set_line_width(cr, line_width_);
		gdk_cairo_set_source_rgba(cr, &stroke_color_);
		cairo_stroke(cr);
	}

	cairo_restore(cr);
}

bool TegCanvasRect::contains_point(double x, double y) const
{
	if (!visible_) {
		return false;
	}
	return x >= x_ && x <= x_ + width_ && y >= y_ && y <= y_ + height_;
}

void TegCanvasRect::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	x1 = x_;
	y1 = y_;
	x2 = x_ + width_;
	y2 = y_ + height_;
}

//------------------------------------------------------------------------------
// TegCanvasEllipse implementation
//------------------------------------------------------------------------------

TegCanvasEllipse::TegCanvasEllipse(TegCanvas* canvas, double cx, double cy, double rx, double ry)
    : TegCanvasItem(canvas), rx_(rx), ry_(ry)
{
	x_ = cx;  // x_ is center x
	y_ = cy;  // y_ is center y
}

TegCanvasEllipse::TegCanvasEllipse(double cx, double cy, double rx, double ry,
                                   const char* fill_color, const char* stroke_color)
    : TegCanvasItem(nullptr), rx_(rx), ry_(ry)
{
	x_ = cx;  // x_ is center x
	y_ = cy;  // y_ is center y
	if (fill_color) {
		set_fill_color(fill_color);
	}
	if (stroke_color) {
		set_stroke_color(stroke_color);
	}
}

void TegCanvasEllipse::set_fill_color(const char* color)
{
	if (color && strcmp(color, "none") == 0) {
		has_fill_ = false;
	} else {
		has_fill_ = parse_color(color, &fill_color_);
	}
	request_redraw();
}

void TegCanvasEllipse::set_stroke_color(const char* color)
{
	if (color && strcmp(color, "none") == 0) {
		has_stroke_ = false;
	} else {
		has_stroke_ = parse_color(color, &stroke_color_);
	}
	request_redraw();
}

void TegCanvasEllipse::draw(cairo_t* cr)
{
	if (!visible_) {
		return;
	}

	cairo_save(cr);

	// Draw ellipse using arc with scaling
	cairo_translate(cr, x_, y_);
	cairo_scale(cr, rx_, ry_);
	cairo_arc(cr, 0, 0, 1.0, 0, 2 * M_PI);
	cairo_restore(cr);

	cairo_save(cr);

	if (has_fill_) {
		gdk_cairo_set_source_rgba(cr, &fill_color_);
		if (has_stroke_) {
			cairo_fill_preserve(cr);
		} else {
			cairo_fill(cr);
		}
	}

	if (has_stroke_) {
		cairo_set_line_width(cr, line_width_);
		gdk_cairo_set_source_rgba(cr, &stroke_color_);
		cairo_stroke(cr);
	}

	cairo_restore(cr);
}

bool TegCanvasEllipse::contains_point(double x, double y) const
{
	if (!visible_) {
		return false;
	}

	// Check if point is inside ellipse
	double dx = (x - x_) / rx_;
	double dy = (y - y_) / ry_;
	return (dx * dx + dy * dy) <= 1.0;
}

void TegCanvasEllipse::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	x1 = x_ - rx_;
	y1 = y_ - ry_;
	x2 = x_ + rx_;
	y2 = y_ + ry_;
}

//------------------------------------------------------------------------------
// TegCanvasText implementation
//------------------------------------------------------------------------------

TegCanvasText::TegCanvasText(TegCanvas* canvas, const char* text, double x, double y,
                             double width, TegCanvasAnchor anchor)
    : TegCanvasItem(canvas), text_(text ? text : ""), width_(width), anchor_(anchor)
{
	x_ = x;
	y_ = y;
}

TegCanvasText::TegCanvasText(const char* text, double x, double y, double width,
                             TegCanvasAnchor anchor, const char* font,
                             const char* fill_color)
    : TegCanvasItem(nullptr), text_(text ? text : ""), width_(width), anchor_(anchor)
{
	x_ = x;
	y_ = y;
	if (font) {
		font_ = font;
	}
	if (fill_color) {
		set_fill_color(fill_color);
	}
}

void TegCanvasText::set_text(const char* text)
{
	text_ = text ? text : "";
	if (cached_layout_) {
		g_object_unref(cached_layout_);
		cached_layout_ = nullptr;
	}
	request_redraw();
}

void TegCanvasText::set_font(const char* font)
{
	font_ = font ? font : "Sans 10";
	if (cached_layout_) {
		g_object_unref(cached_layout_);
		cached_layout_ = nullptr;
	}
	request_redraw();
}

void TegCanvasText::set_fill_color(const char* color)
{
	parse_color(color, &fill_color_);
	request_redraw();
}

void TegCanvasText::update_layout(cairo_t* cr) const
{
	if (cached_layout_) {
		return;
	}

	cached_layout_ = pango_cairo_create_layout(cr);
	pango_layout_set_text(cached_layout_, text_.c_str(), -1);

	PangoFontDescription* font_desc = pango_font_description_from_string(font_.c_str());
	pango_layout_set_font_description(cached_layout_, font_desc);
	pango_font_description_free(font_desc);

	if (width_ > 0) {
		pango_layout_set_width(cached_layout_, (int)(width_ * PANGO_SCALE));
	}

	int w, h;
	pango_layout_get_pixel_size(cached_layout_, &w, &h);
	cached_text_width_ = w;
	cached_text_height_ = h;
}

void TegCanvasText::draw(cairo_t* cr)
{
	if (!visible_ || text_.empty()) {
		return;
	}

	cairo_save(cr);

	update_layout(cr);

	// Calculate position based on anchor
	double draw_x = x_;
	double draw_y = y_;

	switch (anchor_) {
	case TegCanvasAnchor::CENTER:
		draw_x -= cached_text_width_ / 2;
		draw_y -= cached_text_height_ / 2;
		break;
	case TegCanvasAnchor::NORTH:
		draw_x -= cached_text_width_ / 2;
		break;
	case TegCanvasAnchor::NORTH_WEST:
		// Default position
		break;
	case TegCanvasAnchor::NORTH_EAST:
		draw_x -= cached_text_width_;
		break;
	case TegCanvasAnchor::SOUTH:
		draw_x -= cached_text_width_ / 2;
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::SOUTH_WEST:
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::SOUTH_EAST:
		draw_x -= cached_text_width_;
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::WEST:
		draw_y -= cached_text_height_ / 2;
		break;
	case TegCanvasAnchor::EAST:
		draw_x -= cached_text_width_;
		draw_y -= cached_text_height_ / 2;
		break;
	}

	cairo_move_to(cr, draw_x, draw_y);
	gdk_cairo_set_source_rgba(cr, &fill_color_);
	pango_cairo_show_layout(cr, cached_layout_);

	cairo_restore(cr);
}

bool TegCanvasText::contains_point(double x, double y) const
{
	if (!visible_ || text_.empty()) {
		return false;
	}

	double x1, y1, x2, y2;
	get_bounds(x1, y1, x2, y2);
	return x >= x1 && x <= x2 && y >= y1 && y <= y2;
}

void TegCanvasText::get_bounds(double& x1, double& y1, double& x2, double& y2) const
{
	double draw_x = x_;
	double draw_y = y_;

	switch (anchor_) {
	case TegCanvasAnchor::CENTER:
		draw_x -= cached_text_width_ / 2;
		draw_y -= cached_text_height_ / 2;
		break;
	case TegCanvasAnchor::NORTH:
		draw_x -= cached_text_width_ / 2;
		break;
	case TegCanvasAnchor::NORTH_WEST:
		break;
	case TegCanvasAnchor::NORTH_EAST:
		draw_x -= cached_text_width_;
		break;
	case TegCanvasAnchor::SOUTH:
		draw_x -= cached_text_width_ / 2;
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::SOUTH_WEST:
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::SOUTH_EAST:
		draw_x -= cached_text_width_;
		draw_y -= cached_text_height_;
		break;
	case TegCanvasAnchor::WEST:
		draw_y -= cached_text_height_ / 2;
		break;
	case TegCanvasAnchor::EAST:
		draw_x -= cached_text_width_;
		draw_y -= cached_text_height_ / 2;
		break;
	}

	x1 = draw_x;
	y1 = draw_y;
	x2 = draw_x + cached_text_width_;
	y2 = draw_y + cached_text_height_;
}

//------------------------------------------------------------------------------
// TegCanvas implementation
//------------------------------------------------------------------------------

TegCanvas::TegCanvas()
{
	widget_ = gtk_drawing_area_new();
	root_ = std::make_unique<TegCanvasGroup>(this, 0, 0);

	gtk_widget_set_can_focus(widget_, TRUE);
	gtk_widget_add_events(widget_,
	                      GDK_BUTTON_PRESS_MASK |
	                      GDK_BUTTON_RELEASE_MASK |
	                      GDK_POINTER_MOTION_MASK |
	                      GDK_ENTER_NOTIFY_MASK |
	                      GDK_LEAVE_NOTIFY_MASK |
	                      GDK_SCROLL_MASK);

	g_signal_connect(widget_, "draw", G_CALLBACK(on_draw), this);
	g_signal_connect(widget_, "button-press-event", G_CALLBACK(on_button_press), this);
	g_signal_connect(widget_, "button-release-event", G_CALLBACK(on_button_release), this);
	g_signal_connect(widget_, "motion-notify-event", G_CALLBACK(on_motion_notify), this);
	g_signal_connect(widget_, "scroll-event", G_CALLBACK(on_scroll), this);
}

TegCanvas::~TegCanvas()
{
	// root_ will be automatically deleted by unique_ptr
}

void TegCanvas::set_bounds(double x1, double y1, double x2, double y2)
{
	bounds_x1_ = x1;
	bounds_y1_ = y1;
	bounds_x2_ = x2;
	bounds_y2_ = y2;
}

void TegCanvas::set_scale(double scale)
{
	scale_ = scale;
	queue_draw();
}

void TegCanvas::queue_draw()
{
	if (widget_) {
		gtk_widget_queue_draw(widget_);
	}
}

void TegCanvas::pointer_grab(TegCanvasItem* item, guint32 time)
{
	grabbed_item_ = item;
}

void TegCanvas::pointer_ungrab(TegCanvasItem* item, guint32 time)
{
	if (grabbed_item_ == item) {
		grabbed_item_ = nullptr;
	}
}

void TegCanvas::remove_item(TegCanvasItem* item)
{
	if (!item) {
		return;
	}

	auto* parent = item->get_parent();
	if (parent) {
		auto* group = dynamic_cast<TegCanvasGroup*>(parent);
		if (group) {
			group->remove_child(item);
		}
	}
	delete item;
}

void TegCanvas::transform_coords(double& x, double& y)
{
	x = x / scale_;
	y = y / scale_;
}

TegCanvasItem* TegCanvas::find_item_at_recursive(TegCanvasItem* item, double x, double y)
{
	if (!item || !item->is_visible()) {
		return nullptr;
	}

	auto* group = dynamic_cast<TegCanvasGroup*>(item);
	if (group) {
		double local_x = x - group->get_x();
		double local_y = y - group->get_y();

		// Check children in reverse order (top to bottom)
		const auto& children = group->get_children();
		for (auto it = children.rbegin(); it != children.rend(); ++it) {
			TegCanvasItem* found = find_item_at_recursive(*it, local_x, local_y);
			if (found) {
				return found;
			}
		}

		// Check if group itself handles events
		if (group->contains_point(x, y)) {
			return group;
		}
	} else if (item->contains_point(x, y)) {
		return item;
	}

	return nullptr;
}

TegCanvasItem* TegCanvas::get_item_at(double x, double y)
{
	return find_item_at_recursive(root_.get(), x, y);
}

gboolean TegCanvas::on_draw(GtkWidget* widget, cairo_t* cr, gpointer data)
{
	TegCanvas* canvas = static_cast<TegCanvas*>(data);

	cairo_save(cr);
	cairo_scale(cr, canvas->scale_, canvas->scale_);

	if (canvas->root_) {
		canvas->root_->draw(cr);
	}

	cairo_restore(cr);

	return FALSE;
}

gboolean TegCanvas::on_button_press(GtkWidget* widget, GdkEventButton* event, gpointer data)
{
	TegCanvas* canvas = static_cast<TegCanvas*>(data);

	double x = event->x;
	double y = event->y;
	canvas->transform_coords(x, y);

	TegCanvasItem* item = canvas->get_item_at(x, y);
	if (item) {
		// Walk up the parent chain to find an item that handles the event
		TegCanvasItem* current = item;
		while (current) {
			if (current->handle_button_press(event)) {
				return TRUE;
			}
			current = current->get_parent();
		}
	}

	return FALSE;
}

gboolean TegCanvas::on_button_release(GtkWidget* widget, GdkEventButton* event, gpointer data)
{
	TegCanvas* canvas = static_cast<TegCanvas*>(data);

	if (canvas->grabbed_item_) {
		canvas->grabbed_item_->handle_button_release(event);
		return TRUE;
	}

	double x = event->x;
	double y = event->y;
	canvas->transform_coords(x, y);

	TegCanvasItem* item = canvas->get_item_at(x, y);
	if (item) {
		TegCanvasItem* current = item;
		while (current) {
			if (current->handle_button_release(event)) {
				return TRUE;
			}
			current = current->get_parent();
		}
	}

	return FALSE;
}

gboolean TegCanvas::on_motion_notify(GtkWidget* widget, GdkEventMotion* event, gpointer data)
{
	TegCanvas* canvas = static_cast<TegCanvas*>(data);

	double x = event->x;
	double y = event->y;
	canvas->transform_coords(x, y);

	// Handle grabbed item first
	if (canvas->grabbed_item_) {
		canvas->grabbed_item_->handle_motion_notify(event);
		return TRUE;
	}

	TegCanvasItem* item = canvas->get_item_at(x, y);

	// Handle enter/leave events
	if (item != canvas->hover_item_) {
		if (canvas->hover_item_) {
			GdkEventCrossing leave_event = {};
			leave_event.type = GDK_LEAVE_NOTIFY;
			leave_event.x = event->x;
			leave_event.y = event->y;
			canvas->hover_item_->handle_leave_notify(&leave_event);
		}
		if (item) {
			GdkEventCrossing enter_event = {};
			enter_event.type = GDK_ENTER_NOTIFY;
			enter_event.x = event->x;
			enter_event.y = event->y;
			item->handle_enter_notify(&enter_event);
		}
		canvas->hover_item_ = item;
	}

	if (item) {
		TegCanvasItem* current = item;
		while (current) {
			if (current->handle_motion_notify(event)) {
				return TRUE;
			}
			current = current->get_parent();
		}
	}

	return FALSE;
}

gboolean TegCanvas::on_scroll(GtkWidget* widget, GdkEventScroll* event, gpointer data)
{
	TegCanvas* canvas = static_cast<TegCanvas*>(data);

	double x = event->x;
	double y = event->y;
	canvas->transform_coords(x, y);

	TegCanvasItem* item = canvas->get_item_at(x, y);
	if (item) {
		TegCanvasItem* current = item;
		while (current) {
			if (current->handle_scroll(event)) {
				return TRUE;
			}
			current = current->get_parent();
		}
	}

	return FALSE;
}

}
