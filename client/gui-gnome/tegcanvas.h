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
 * @file tegcanvas.h
 * Canvas abstraction layer using GtkDrawingArea and Cairo
 * Replacement for GooCanvas functionality
 */

#pragma once

#include <gtk/gtk.h>
#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <vector>
#include <string>
#include <memory>
#include <functional>

namespace teg::client::callbacks
{

// Forward declarations
class TegCanvas;
class TegCanvasItem;

/**
 * Anchor positions for text and items
 */
enum class TegCanvasAnchor {
	CENTER,
	NORTH,
	NORTH_WEST,
	NORTH_EAST,
	SOUTH,
	SOUTH_WEST,
	SOUTH_EAST,
	WEST,
	EAST
};

// Convenience constants for anchor positions
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_CENTER = TegCanvasAnchor::CENTER;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_NORTH = TegCanvasAnchor::NORTH;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_NORTH_WEST = TegCanvasAnchor::NORTH_WEST;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_NORTH_EAST = TegCanvasAnchor::NORTH_EAST;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_SOUTH = TegCanvasAnchor::SOUTH;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_SOUTH_WEST = TegCanvasAnchor::SOUTH_WEST;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_SOUTH_EAST = TegCanvasAnchor::SOUTH_EAST;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_WEST = TegCanvasAnchor::WEST;
constexpr TegCanvasAnchor TEG_CANVAS_ANCHOR_EAST = TegCanvasAnchor::EAST;

/**
 * Base class for all canvas items
 */
class TegCanvasItem {
public:
	TegCanvasItem(TegCanvas* canvas);
	virtual ~TegCanvasItem();

	virtual void draw(cairo_t* cr) = 0;
	virtual bool contains_point(double x, double y) const;

	void set_visible(bool visible);
	bool is_visible() const { return visible_; }

	void set_position(double x, double y);
	double get_x() const { return x_; }
	double get_y() const { return y_; }

	void set_parent(TegCanvasItem* parent) { parent_ = parent; }
	TegCanvasItem* get_parent() const { return parent_; }

	TegCanvas* get_canvas() const { return canvas_; }

	void raise_to_top();
	void lower_to_bottom();

	// Event handling
	using ButtonPressHandler = std::function<bool(GdkEventButton*)>;
	using ButtonReleaseHandler = std::function<bool(GdkEventButton*)>;
	using MotionNotifyHandler = std::function<bool(GdkEventMotion*)>;
	using EnterNotifyHandler = std::function<bool(GdkEventCrossing*)>;
	using LeaveNotifyHandler = std::function<bool(GdkEventCrossing*)>;
	using ScrollHandler = std::function<bool(GdkEventScroll*)>;

	void set_button_press_handler(ButtonPressHandler handler) { button_press_handler_ = handler; }
	void set_button_release_handler(ButtonReleaseHandler handler) { button_release_handler_ = handler; }
	void set_motion_notify_handler(MotionNotifyHandler handler) { motion_notify_handler_ = handler; }
	void set_enter_notify_handler(EnterNotifyHandler handler) { enter_notify_handler_ = handler; }
	void set_leave_notify_handler(LeaveNotifyHandler handler) { leave_notify_handler_ = handler; }
	void set_scroll_handler(ScrollHandler handler) { scroll_handler_ = handler; }

	bool handle_button_press(GdkEventButton* event);
	bool handle_button_release(GdkEventButton* event);
	bool handle_motion_notify(GdkEventMotion* event);
	bool handle_enter_notify(GdkEventCrossing* event);
	bool handle_leave_notify(GdkEventCrossing* event);
	bool handle_scroll(GdkEventScroll* event);

	// Bounds
	virtual void get_bounds(double& x1, double& y1, double& x2, double& y2) const;

protected:
	TegCanvas* canvas_;
	TegCanvasItem* parent_ = nullptr;
	double x_ = 0.0;
	double y_ = 0.0;
	bool visible_ = true;

	ButtonPressHandler button_press_handler_;
	ButtonReleaseHandler button_release_handler_;
	MotionNotifyHandler motion_notify_handler_;
	EnterNotifyHandler enter_notify_handler_;
	LeaveNotifyHandler leave_notify_handler_;
	ScrollHandler scroll_handler_;

	void request_redraw();
};

/**
 * Group item - contains other items with relative positioning
 */
class TegCanvasGroup : public TegCanvasItem {
public:
	TegCanvasGroup(TegCanvas* canvas, double x = 0.0, double y = 0.0);
	TegCanvasGroup(double x = 0.0, double y = 0.0);  // For deferred canvas attachment
	~TegCanvasGroup() override;

	void draw(cairo_t* cr) override;
	bool contains_point(double x, double y) const override;

	void add_child(TegCanvasItem* item);
	void remove_child(TegCanvasItem* item);
	void clear_children();

	const std::vector<TegCanvasItem*>& get_children() const { return children_; }

	void get_bounds(double& x1, double& y1, double& x2, double& y2) const override;

	// Translate the group (and all children)
	void translate(double dx, double dy);

private:
	std::vector<TegCanvasItem*> children_;
};

/**
 * Image item - displays a GdkPixbuf
 */
class TegCanvasImage : public TegCanvasItem {
public:
	TegCanvasImage(TegCanvas* canvas, GdkPixbuf* pixbuf, double x, double y);
	TegCanvasImage(GdkPixbuf* pixbuf, double x, double y);  // For deferred canvas attachment
	~TegCanvasImage() override;

	void draw(cairo_t* cr) override;
	bool contains_point(double x, double y) const override;

	void set_pixbuf(GdkPixbuf* pixbuf);
	GdkPixbuf* get_pixbuf() const { return pixbuf_; }

	double get_width() const { return width_; }
	double get_height() const { return height_; }

	void set_alpha(double alpha) { alpha_ = alpha; request_redraw(); }
	double get_alpha() const { return alpha_; }

	void set_scale_to_fit(bool enabled, double target_width = 0, double target_height = 0);

	void get_bounds(double& x1, double& y1, double& x2, double& y2) const override;

private:
	GdkPixbuf* pixbuf_ = nullptr;
	cairo_surface_t* surface_ = nullptr;
	double width_ = 0.0;
	double height_ = 0.0;
	double alpha_ = 1.0;
	bool scale_to_fit_ = false;
	double target_width_ = 0.0;
	double target_height_ = 0.0;

	void update_surface();
};

/**
 * Rectangle item
 */
class TegCanvasRect : public TegCanvasItem {
public:
	TegCanvasRect(TegCanvas* canvas, double x, double y, double width, double height);
	TegCanvasRect(double x, double y, double width, double height,
	              const char* fill_color = nullptr, const char* stroke_color = nullptr);

	void draw(cairo_t* cr) override;
	bool contains_point(double x, double y) const override;

	void set_fill_color(const char* color);
	void set_stroke_color(const char* color);
	void set_line_width(double width) { line_width_ = width; request_redraw(); }

	void get_bounds(double& x1, double& y1, double& x2, double& y2) const override;

private:
	double width_;
	double height_;
	double line_width_ = 1.0;
	GdkRGBA fill_color_ = {0, 0, 0, 1};
	GdkRGBA stroke_color_ = {0, 0, 0, 1};
	bool has_fill_ = true;
	bool has_stroke_ = true;
};

/**
 * Ellipse item
 */
class TegCanvasEllipse : public TegCanvasItem {
public:
	TegCanvasEllipse(TegCanvas* canvas, double cx, double cy, double rx, double ry);
	TegCanvasEllipse(double cx, double cy, double rx, double ry,
	                 const char* fill_color = nullptr, const char* stroke_color = nullptr);

	void draw(cairo_t* cr) override;
	bool contains_point(double x, double y) const override;

	void set_fill_color(const char* color);
	void set_stroke_color(const char* color);
	void set_line_width(double width) { line_width_ = width; request_redraw(); }

	double get_radius_x() const { return rx_; }
	double get_radius_y() const { return ry_; }

	void get_bounds(double& x1, double& y1, double& x2, double& y2) const override;

private:
	double rx_;  // radius x (x_ and y_ are center)
	double ry_;  // radius y
	double line_width_ = 1.0;
	GdkRGBA fill_color_ = {0, 0, 0, 1};
	GdkRGBA stroke_color_ = {0, 0, 0, 1};
	bool has_fill_ = true;
	bool has_stroke_ = true;
};

/**
 * Text item
 */
class TegCanvasText : public TegCanvasItem {
public:
	TegCanvasText(TegCanvas* canvas, const char* text, double x, double y,
	              double width, TegCanvasAnchor anchor);
	TegCanvasText(const char* text, double x, double y, double width,
	              TegCanvasAnchor anchor, const char* font = nullptr,
	              const char* fill_color = nullptr);

	void draw(cairo_t* cr) override;
	bool contains_point(double x, double y) const override;

	void set_text(const char* text);
	const std::string& get_text() const { return text_; }

	void set_font(const char* font);
	void set_fill_color(const char* color);

	void get_bounds(double& x1, double& y1, double& x2, double& y2) const override;

private:
	std::string text_;
	std::string font_ = "Sans 10";
	double width_;
	TegCanvasAnchor anchor_;
	GdkRGBA fill_color_ = {0, 0, 0, 1};
	mutable PangoLayout* cached_layout_ = nullptr;
	mutable double cached_text_width_ = 0;
	mutable double cached_text_height_ = 0;

	void update_layout(cairo_t* cr) const;
};

/**
 * Main canvas widget wrapping GtkDrawingArea
 */
class TegCanvas {
public:
	TegCanvas();
	~TegCanvas();

	GtkWidget* get_widget() const { return widget_; }

	void set_bounds(double x1, double y1, double x2, double y2);
	void set_scale(double scale);
	double get_scale() const { return scale_; }

	TegCanvasGroup* get_root() { return root_.get(); }

	void queue_draw();

	// Pointer grab for drag operations
	void pointer_grab(TegCanvasItem* item, guint32 time);
	void pointer_ungrab(TegCanvasItem* item, guint32 time);

	// Item management
	void remove_item(TegCanvasItem* item);

	// Find item at position
	TegCanvasItem* get_item_at(double x, double y);

private:
	GtkWidget* widget_;
	std::unique_ptr<TegCanvasGroup> root_;
	double scale_ = 1.0;
	double bounds_x1_ = 0, bounds_y1_ = 0;
	double bounds_x2_ = 100, bounds_y2_ = 100;

	TegCanvasItem* grabbed_item_ = nullptr;
	TegCanvasItem* hover_item_ = nullptr;

	static gboolean on_draw(GtkWidget* widget, cairo_t* cr, gpointer data);
	static gboolean on_button_press(GtkWidget* widget, GdkEventButton* event, gpointer data);
	static gboolean on_button_release(GtkWidget* widget, GdkEventButton* event, gpointer data);
	static gboolean on_motion_notify(GtkWidget* widget, GdkEventMotion* event, gpointer data);
	static gboolean on_scroll(GtkWidget* widget, GdkEventScroll* event, gpointer data);

	void transform_coords(double& x, double& y);
	TegCanvasItem* find_item_at_recursive(TegCanvasItem* item, double x, double y);
};

// Helper functions to parse color strings
bool parse_color(const char* color_str, GdkRGBA* rgba);

}
