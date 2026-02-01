/* Tenes Empanadas Graciela
 *
 * Copyright (C) 2000 Ricardo Quesada
 *
 * Author: Ricardo Calixto Quesada <rquesada@core-sdi.com>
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
 * @file armies.c
 * Muestra las fichas que hay que poner
 */
#ifdef HAVE_CONFIG_H
#  include <config.h>
#endif

#include "armies.h"

#include <glib/gi18n.h>

#include "tegcanvas.h"
#include "client.h"
#include "interface.h"
#include "support.h"
#include "themes.h"
#include "fonts.h"

namespace teg::client::callbacks
{

extern TTheme	gui_theme;

static ARMIES_POS armies_prop[CONT_CANT+1] = {
	{0, 0, NULL},
	{0, 0, NULL},
	{0, 0, NULL},
	{0, 0, NULL},
	{0, 0, NULL},
	{0, 0, NULL},
	{0, 0, NULL},
};

static int initialized=0;

TegCanvasGroup *armies_group = nullptr;

static double x, y;
static double new_x, new_y;
static double item_x, item_y;
static gboolean dragging;

static bool button_press_handler(GdkEventButton *event)
{
	if(!dragging && event->button == 1) {
		item_x = event->x;
		item_y = event->y;
		dragging = TRUE;
		x = armies_group->get_x();
		y = armies_group->get_y();
		if (teg_canvas_map) {
			teg_canvas_map->pointer_grab(armies_group, event->time);
		}
	}

	return FALSE;
}

static bool motion_notify_handler(GdkEventMotion *event)
{
	if(dragging && (event->state & GDK_BUTTON1_MASK)) {
		new_x = event->x - x;
		new_y = event->y - y;
		armies_group->set_position(item_x + new_x, item_y + new_y);
	}

	return FALSE;
}

static bool button_release_handler(GdkEventButton *event)
{
	if(dragging && armies_group != nullptr) {
		if (teg_canvas_map) {
			teg_canvas_map->pointer_ungrab(armies_group, event->time);
		}
		dragging = FALSE;
	}

	return FALSE;
}

static TEG_STATUS armies_view_cant_x_cont(int i)
{
	char buffer[200];

	memset(buffer, 0, sizeof(buffer));

	if(i<0 || i > CONT_CANT) {
		return TEG_STATUS_ERROR;
	}

	if(armies_prop[i].armies_text) {
		armies_group->remove_child(armies_prop[i].armies_text);
		delete armies_prop[i].armies_text;
		armies_prop[i].armies_text = NULL;
	}

	if(armies_prop[i].cant < 0) {
		snprintf(buffer, sizeof(buffer)-1, "%d", 0);
	} else {
		snprintf(buffer, sizeof(buffer)-1, "%d", armies_prop[i].cant);
	}

	armies_prop[i].armies_text = new TegCanvasText(
	    teg_canvas_map,
	    buffer,
	    (double) 120,
	    (double) i*12+16,
	    (double) -1,
	    TegCanvasAnchor::NORTH_EAST);

	armies_prop[i].armies_text->set_font(HELVETICA_10_FONT);
	armies_prop[i].armies_text->set_fill_color(
	    (armies_prop[i].cant > 0) ? "black" : "grey");

	armies_group->add_child(armies_prop[i].armies_text);

	return TEG_STATUS_SUCCESS;
}

static void armies_view_cant()
{
	int i;
	char buffer[200];

	memset(buffer, 0, sizeof(buffer));

	armies_group->raise_to_top();

	for(i=0; i<CONT_CANT; i++) {
		armies_view_cant_x_cont(i);
	}

	if(armies_prop[CONT_CANT].armies_text) {
		armies_group->remove_child(armies_prop[CONT_CANT].armies_text);
		delete armies_prop[CONT_CANT].armies_text;
		armies_prop[CONT_CANT].armies_text = NULL;
	}

	snprintf(buffer, sizeof(buffer)-1, "%d", armies_prop[CONT_CANT].cant);

	armies_prop[CONT_CANT].armies_text = new TegCanvasText(
	    teg_canvas_map,
	    buffer,
	    (double) 120,
	    (double) 1,
	    (double) -1,
	    TegCanvasAnchor::NORTH_EAST);

	armies_prop[CONT_CANT].armies_text->set_font(HELVETICA_12_FONT);
	armies_prop[CONT_CANT].armies_text->set_fill_color(
	    (armies_prop[CONT_CANT].cant > 0) ? "black" : "grey");

	armies_group->add_child(armies_prop[CONT_CANT].armies_text);
}

TEG_STATUS armies_add(int country)
{
	int cont;
	if(!initialized) {
		return TEG_STATUS_ERROR;
	}

	armies_prop[CONT_CANT].cant--;

	cont = g_countries[country].continente;
	if(armies_prop[cont].orig_cant > 0) {
		armies_prop[cont].cant--;
	}

	armies_view_cant();
	return TEG_STATUS_SUCCESS;
}

TEG_STATUS armies_del(int country)
{
	int cont;
	if(!initialized) {
		return TEG_STATUS_ERROR;
	}

	armies_prop[CONT_CANT].cant++;

	cont = g_countries[country].continente;
	if(armies_prop[cont].orig_cant > 0 &&
	        armies_prop[cont].cant < armies_prop[cont].orig_cant) {
		armies_prop[cont].cant++;
	}

	armies_view_cant();
	return TEG_STATUS_SUCCESS;
}

TEG_STATUS armies_view_more(int cant)
{
	if(!initialized) {
		return TEG_STATUS_ERROR;
	}

	armies_prop[CONT_CANT].cant += cant;

	armies_group->set_visible(true);

	armies_view_cant();

	return TEG_STATUS_SUCCESS;
}

TEG_STATUS armies_view(int cant, int conts)
{
	int i;

	if(!initialized) {
		return TEG_STATUS_ERROR;
	}
	if(!armies_group) {
		return TEG_STATUS_ERROR;
	}

	armies_prop[CONT_CANT].cant = cant + cont_tot(conts);

	for(i=0; i<CONT_CANT; i++) {
		if(conts & 1) {
			armies_prop[i].orig_cant = armies_prop[i].cant = g_conts[i].fichas_x_cont;
		} else {
			armies_prop[i].orig_cant = armies_prop[i].cant = 0;
		}

		conts >>= 1;
	}

	armies_group->set_visible(true);

	armies_view_cant();

	return TEG_STATUS_SUCCESS;
}

TEG_STATUS armies_unview()
{
	if(!initialized) {
		return TEG_STATUS_ERROR;
	}

	armies_group->set_visible(false);
	return TEG_STATUS_SUCCESS;
}

static void setup_dnd_handlers(TegCanvasGroup *group)
{
	group->set_button_press_handler([](GdkEventButton *event) {
		return button_press_handler(event);
	});
	group->set_motion_notify_handler([](GdkEventMotion *event) {
		return motion_notify_handler(event);
	});
	group->set_button_release_handler([](GdkEventButton *event) {
		return button_release_handler(event);
	});
}

TEG_STATUS armies_init(TegCanvasGroup *group)
{
	int i;

	if(!group) {
		return TEG_STATUS_ERROR;
	}

	if(initialized) {
		return TEG_STATUS_ERROR;
	}

	armies_group = new TegCanvasGroup(
	    teg_canvas_map,
	    (float) gui_theme.armies_x,
	    (float) gui_theme.armies_y);

	group->add_child(armies_group);

	if(armies_group) {
		TegCanvasRect *rect = new TegCanvasRect(
		    teg_canvas_map,
		    0.0,
		    0.0,
		    (double) 100,
		    (double) 90);

		rect->set_stroke_color("none");
		rect->set_line_width(0.0);

		if(gui_theme.armies_background) {
			rect->set_fill_color("light yellow");
			rect->set_stroke_color("black");
		}

		armies_group->add_child(rect);

		TegCanvasText *total_label = new TegCanvasText(
		    teg_canvas_map,
		    _("Total"),
		    (double) 1,
		    (double) 1,
		    (double) -1,
		    TegCanvasAnchor::NORTH_WEST);

		total_label->set_font(HELVETICA_12_FONT);
		total_label->set_fill_color("black");

		armies_group->add_child(total_label);

		for(i=0; i<CONT_CANT; i++) {
			TegCanvasText *cont_label = new TegCanvasText(
			    teg_canvas_map,
			    cont_get_name(i),
			    (double) 1,
			    (double) i*12+16,
			    (double) -1,
			    TegCanvasAnchor::NORTH_WEST);

			cont_label->set_font(HELVETICA_10_FONT);
			cont_label->set_fill_color("black");

			armies_group->add_child(cont_label);
		};

		armies_group->set_visible(false);

		if(gui_theme.armies_dragable) {
			setup_dnd_handlers(armies_group);
		}
	}

	initialized=1;
	return TEG_STATUS_SUCCESS;
}

}
