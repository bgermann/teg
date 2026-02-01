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
 * @file g_country.c
 */
#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n.h>

#include "tegcanvas.h"
#include "client.h"
#include "interface.h"
#include "g_country.h"
#include "g_cont.h"
#include "support.h"
#include "armies.h"
#include "colors.h"
#include "themes.h"
#include "fonts.h"
#include "priv.h"
#include "status.h"

namespace teg::client::callbacks
{

#undef GENERATE_LIMITROFE
#undef DRAG_DROP_COUNTRIES

struct _G_countries G_countries[COUNTRIES_CANT];

static int initialized = 0;
static double x, y;
static double new_x, new_y;
static double item_x, item_y;
static int dragging;

static bool enter_notify_handler(GdkEventCrossing *event, PCOUNTRY country)
{
	char buff[250];

	if(country->ejercitos > 0) {
		snprintf(buff, sizeof(buff)-1, _("%s armies: %d"), countries_get_name(country->id), country->ejercitos);
	} else {
		snprintf(buff, sizeof(buff)-1, "%s", countries_get_name(country->id));
	}

	gtk_statusbar_push(GTK_STATUSBAR(statusbar),  0, buff);

	gui_private.country_i_am = country->id;
	mainstatus_update();

	switch(ESTADO_GET()) {
	case PLAYER_STATUS_FICHAS:
	case PLAYER_STATUS_FICHAS2:
	case PLAYER_STATUS_FICHASC:
		fichas_enter(country);
		break;
	case PLAYER_STATUS_ATAQUE:
	case PLAYER_STATUS_TROPAS:
		attack_enter(country);
		break;
	case PLAYER_STATUS_REAGRUPE:
		reagrupe_enter(country);
		break;
	default:
		break;
	}

	return TRUE;
}

static bool leave_notify_handler(GdkEventCrossing *event, PCOUNTRY country)
{
	gtk_statusbar_remove_all(GTK_STATUSBAR(statusbar), 0);

	gui_private.country_i_am = -1;
	mainstatus_update();

	switch(ESTADO_GET()) {
	case PLAYER_STATUS_FICHAS:
	case PLAYER_STATUS_FICHAS2:
	case PLAYER_STATUS_FICHASC:
		fichas_leave(country);
		break;
	case PLAYER_STATUS_ATAQUE:
	case PLAYER_STATUS_TROPAS:
		attack_leave(country);
		break;
	case PLAYER_STATUS_REAGRUPE:
		reagrupe_leave(country);
		break;
	default:
		break;
	}

	return FALSE;
}

static bool scroll_handler(GdkEventScroll *event, PCOUNTRY country)
{
	switch(ESTADO_GET()) {
	case PLAYER_STATUS_FICHAS:
	case PLAYER_STATUS_FICHAS2:
	case PLAYER_STATUS_FICHASC:
		switch(event->direction) {
		case GDK_SCROLL_UP:
			if(fichas_add(country) == TEG_STATUS_SUCCESS) {
				G_country_draw_ejer(country->id);
				armies_add(country->id);
			}
			break;
		case GDK_SCROLL_DOWN:
			if(fichas_sub(country) == TEG_STATUS_SUCCESS) {
				G_country_draw_ejer(country->id);
				armies_del(country->id);
			}
		default:
			break;
		}
		break;
	default:
		break;
	}

	return FALSE;
}


static bool button_press_handler(GdkEventButton *event, PCOUNTRY country)
{
	switch(event->button) {
	case 1:
		switch(ESTADO_GET()) {
		case PLAYER_STATUS_FICHAS:
		case PLAYER_STATUS_FICHAS2:
		case PLAYER_STATUS_FICHASC:
			if(fichas_add(country) == TEG_STATUS_SUCCESS) {
				G_country_draw_ejer(country->id);
				armies_add(country->id);
			};
			break;
		case PLAYER_STATUS_ATAQUE:
		case PLAYER_STATUS_TROPAS:
			attack_click(country);
			break;
		case PLAYER_STATUS_REAGRUPE:
			reagrupe_click(country);
			break;
		default:
			break;
		}
		break;

	case 2:
		break;

	case 3:
		switch(ESTADO_GET()) {
		case PLAYER_STATUS_FICHAS:
		case PLAYER_STATUS_FICHAS2:
		case PLAYER_STATUS_FICHASC:
			if(fichas_sub(country) == TEG_STATUS_SUCCESS) {
				G_country_draw_ejer(country->id);
				armies_del(country->id);
			}
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}

	return FALSE;
}

static bool motion_notify_handler(GdkEventMotion *event)
{
	if(dragging && (event->state & GDK_BUTTON1_MASK)) {
		new_x = item_x;
		new_y = item_y;
		// Translation would be done through the group
		x = new_x;
		y = new_y;
	}

	return FALSE;
}

static bool button_release_handler(GdkEventButton *event, TegCanvasGroup *group)
{
	if (teg_canvas_map) {
		teg_canvas_map->pointer_ungrab(group, event->time);
	}
	dragging = FALSE;

	return FALSE;
}

/**
 * @fn void G_country_init()
 * Initialize the countrys from the theme
 */
void G_country_init()
{
	int i;
	TCountry country;

	if(initialized) {
		return;
	}

	for(i=0; i < COUNTRIES_CANT ; i++) {

		/* find continent, find country number */
		int c = g_countries[i].continente;
		int sum, j, p;

		sum=0;
		for(j=0; j<c; j++) {
			sum += g_conts[j].cant_countries;
		}

		p = i - sum;

		if(theme_giveme_country(&country, c, p) == TEG_STATUS_SUCCESS) {
			G_countries[i].x = country.pos_x;
			G_countries[i].y = country.pos_y;
			G_countries[i].x_center = country.army_x;
			G_countries[i].y_center = country.army_y;
			G_countries[i].gfx_name = country.file;
		}
	}

	initialized = 1;
}


static void setup_dnd_handlers(TegCanvasGroup *group, PCOUNTRY country)
{
	group->set_enter_notify_handler([country](GdkEventCrossing *event) {
		return enter_notify_handler(event, country);
	});
	group->set_leave_notify_handler([country](GdkEventCrossing *event) {
		return leave_notify_handler(event, country);
	});
	group->set_button_press_handler([country](GdkEventButton *event) {
		return button_press_handler(event, country);
	});
	group->set_motion_notify_handler([](GdkEventMotion *event) {
		return motion_notify_handler(event);
	});
	group->set_button_release_handler([group](GdkEventButton *event) {
		return button_release_handler(event, group);
	});
	group->set_scroll_handler([country](GdkEventScroll *event) {
		return scroll_handler(event, country);
	});
}

/**
 * @fn void G_country_create( int country )
 * Crea el country country
 * @param country numero de country a crear
 */
void G_country_create(int country)
{
	if(!initialized) {
		G_country_init();
	}

	G_countries[country].country_group = new TegCanvasGroup(
	    teg_canvas_map,
	    (float) G_countries[country].x,
	    (float) G_countries[country].y);

	G_conts[g_countries[country].continente].cont_group->add_child(
	    G_countries[country].country_group);

	if(G_countries[country].country_group != NULL)
		setup_dnd_handlers(G_countries[country].country_group,
		                   &g_countries[country]);
}

/* Draw the country 'country' */
void G_country_draw(int country)
{
	GdkPixbuf *im;
	char name[200];

	snprintf(name, sizeof(name)-1, "%s", G_countries[country].gfx_name);
	name[sizeof(name)-1]=0;

	auto fpath = theme_load_file(name);
	char const*const filename = fpath ? fpath->c_str() : nullptr;

	im = gdk_pixbuf_new_from_file(filename, NULL);

	if(im == NULL) {

		textmsg(M_ERR, _("Error, couldn't find file: %s"), G_countries[country].gfx_name);
		g_warning("Could not find country %s file", G_countries[country].gfx_name);

	} else {

		G_countries[country].x_len = gdk_pixbuf_get_width(im);
		G_countries[country].y_len = gdk_pixbuf_get_height(im);

		G_countries[country].country_item = new TegCanvasImage(
		    teg_canvas_map,
		    im,
		    0.0,
		    0.0);

		G_countries[country].country_group->add_child(
		    G_countries[country].country_item);

		g_object_unref(im);
	};
}

/* draw the armies of a given country */
void G_country_draw_ejer(int country)
{
	PCPLAYER j;
	double size, size_tmp;
	int color;
	int x, y;
	char size_string[10];

	color = 6;
	if(player_whois(g_countries[country].numjug, &j) == TEG_STATUS_SUCCESS) {
		if(j->color >=0 && j->color < maximum_player_count) {
			color = j->color;
		}
	} else {
		color = maximum_player_count;
	}

	switch(g_countries[country].ejercitos) {
	case 0:
		size = 4;
		size_tmp = 0;
		break;
	case 1:
		size = 6;
		size_tmp = 0;
		break;
	case -1:
	case 2:
		size = 6;
		size_tmp = 1;
		break;
	case 3:
		size = 7;
		size_tmp = 0;
		break;
	case 4:
		size = 7;
		size_tmp = 1;
		break;
	case 5:
		size = 8;
		size_tmp = 0;
		break;
	case 6:
		size = 8;
		size_tmp = 1;
		break;
	case 7:
		size = 9;
		size_tmp = 0;
		break;
	case 8:
		size = 9;
		size_tmp = 1;
		break;
	case 9:
		size = 10;
		size_tmp = 0;
		break;
	case 10:
		size = 10;
		size_tmp = 1;
		break;
	default:
		size = 11;
		size_tmp = 0;
		break;
	}

	if(G_countries[country].ellip_item != NULL) {
		G_countries[country].country_group->remove_child(
		    G_countries[country].ellip_item);
		delete G_countries[country].ellip_item;
		G_countries[country].ellip_item = NULL;
	}

	if(G_countries[country].text_item != NULL) {
		G_countries[country].country_group->remove_child(
		    G_countries[country].text_item);
		delete G_countries[country].text_item;
		G_countries[country].text_item = NULL;
	}

	if(G_countries[country].country_group == NULL) {
		g_warning("G_country_draw_ejer()");
		return;
	}

	/* crear elipse */
	x = G_countries[country].x_len + G_countries[country].x_center;
	y = G_countries[country].y_len + G_countries[country].y_center;

	TegCanvasEllipse *e = new TegCanvasEllipse(
	    teg_canvas_map,
	    (double) x/2,
	    (double) y/2,
	    (double) size+size_tmp,
	    (double) size+size_tmp);

	e->set_fill_color(G_colores[color].ellip_color);
	e->set_stroke_color("black");
	e->set_line_width(1.0);

	G_countries[country].country_group->add_child(e);
	G_countries[country].ellip_item = e;

	gui_country_select(g_countries[country].id);

	/* crear numero */
	if(g_countries[country].ejercitos) {
		if(g_countries[country].ejercitos == -1) {
			sprintf(size_string, "%s", "?");
		} else {
			sprintf(size_string, "%d", g_countries[country].ejercitos);
		}

		TegCanvasText *text = new TegCanvasText(
		    teg_canvas_map,
		    size_string,
		    (double) x/2,
		    (double) y/2,
		    -1,
		    TegCanvasAnchor::CENTER);

		text->set_font(HELVETICA_10_FONT);
		text->set_fill_color(G_colores[color].text_color);

		G_countries[country].country_group->add_child(text);
		G_countries[country].text_item = text;
	} else {
		G_countries[country].text_item = NULL;
	}
}

/*
 * Funciones GUI
 */
/**
 * @fn TEG_STATUS gui_country_select(int country)
 * selecciona un country
 * @param country country a seleccionar
 */
TEG_STATUS gui_country_select(int country)
{
	if(country < 0 || country >= COUNTRIES_CANT) {
		return TEG_STATUS_ERROR;
	}

	TegCanvasEllipse *ellip = G_countries[country].ellip_item;
	if (!ellip) {
		return TEG_STATUS_ERROR;
	}

	if(g_countries[country].selected == COUNTRY_SELECT_NONE) {
		ellip->set_stroke_color("black");
		ellip->set_line_width(1.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_FICHAS_IN) {
		ellip->set_stroke_color("white");
		ellip->set_line_width(2.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_FICHAS_OUT) {
		ellip->set_stroke_color("DarkOrange1");
		ellip->set_line_width(2.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_ATTACK_ENTER) {
		ellip->set_stroke_color("white");
		ellip->set_line_width(2.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_ATTACK) {
		ellip->set_stroke_color("red");
		ellip->set_line_width(3.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_REGROUP_ENTER) {
		ellip->set_stroke_color("white");
		ellip->set_line_width(2.0);
	}
	if(g_countries[country].selected & COUNTRY_SELECT_REGROUP) {
		ellip->set_stroke_color("blue");
		ellip->set_line_width(2.0);
	}

	if(g_countries[country].selected & COUNTRY_SELECT_ATTACK_SRC) {
		ellip->set_stroke_color("white");
		ellip->set_line_width(2.0);
	}

	if(g_countries[country].selected & COUNTRY_SELECT_ATTACK_DST) {
		ellip->set_stroke_color("white");
		ellip->set_line_width(2.0);
	}

	return TEG_STATUS_SUCCESS;
}

/**
 * @fn TEG_STATUS g_country_init()
 * Initialize the countries
 */
TEG_STATUS g_country_init()
{
	return TEG_STATUS_SUCCESS;
}

}
