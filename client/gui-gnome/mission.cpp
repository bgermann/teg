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
 * @file mission.c
 * Crea las tarjetas que fueron obtenidas
 */
#ifdef HAVE_CONFIG_H
#  include <config.h>
#endif

#include <glib/gi18n.h>

#include "client.h"

#include "../common/missions.h"
#include "chatline.h"
#include "callbacks.h"
#include "interface.h"
#include "support.h"
#include "mission.h"
#include "fonts.h"
#include "tegcanvas.h"

namespace teg::client::callbacks
{

static GdkPixbuf *tar_mission = NULL;
static int mission_number = -1;

static TEG_STATUS mission_load()
{
	if(!tar_mission) {
		tar_mission = gdk_pixbuf_new_from_file(
		                  load_pixmap_file("objetivo.png").c_str(), NULL);
		if(tar_mission == NULL) {
			g_warning(_("Error, couldn't find file: objetivo.png"));
			return TEG_STATUS_ERROR;
		}
	}

	return TEG_STATUS_SUCCESS;
}

static TegCanvas     *canvas=NULL;
static TegCanvasText *imagetxt=NULL;
static TegCanvasText *imagetxt2=NULL;

static void nullify_canvas(void)
{
	canvas = NULL;
	imagetxt = NULL;
	imagetxt2 = NULL;
}

static TEG_STATUS mission_view_number(GtkWidget *dialog)
{
	if(mission_number == -1) {
		return TEG_STATUS_ERROR;
	}

	if(canvas == NULL) {
		int width = gdk_pixbuf_get_width(tar_mission);
		int height = gdk_pixbuf_get_height(tar_mission);

		canvas = new TegCanvas();
		/* Destroying the dialog unrefs the canvas and all of
		 * its children, however sometimes some of them become
		 * dangling pointers while the logic relies them to be
		 * NULL.  Macros like GOO_IS_CANVAS_ITEM cannot be
		 * used instead because these are invalid objects so a
		 * crash is inevitable.  */
		g_signal_connect_swapped(dialog, "destroy",
		                         G_CALLBACK(nullify_canvas), NULL);
		gtk_widget_set_halign(canvas->get_widget(), GTK_ALIGN_CENTER);
		gtk_widget_set_size_request(canvas->get_widget(), width, height);
		canvas->set_bounds(0, 0, width, height);

		auto *bg_image = new TegCanvasImage(tar_mission, 0.0, 0.0);
		canvas->get_root()->add_child(bg_image);

		g_object_unref(tar_mission);
		tar_mission = NULL;

		gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area
		                           (GTK_DIALOG(dialog))),
		                   canvas->get_widget(), TRUE, TRUE, 0);
	}


	if(imagetxt) {
		canvas->get_root()->remove_child(imagetxt);
		delete imagetxt;
		imagetxt = NULL;
	}

	imagetxt = new TegCanvasText(
	               missions_get_name(mission_number).c_str(),
	               4.0, 10.0,
	               -1.0,
	               TEG_CANVAS_ANCHOR_NORTH_WEST,
	               HELVETICA_12_FONT,
	               "brown");
	canvas->get_root()->add_child(imagetxt);

	if(imagetxt2) {
		canvas->get_root()->remove_child(imagetxt2);
		delete imagetxt2;
		imagetxt2 = NULL;
	}

	if(mission_number == g_game.secret_mission || mission_number == MISSION_COMMON) {
		char *text;

		if(mission_number == g_game.secret_mission) {
			text = _("[This is your secret mission.]");
		} else {
			text = _("[This is the common mission.]");
		}

		imagetxt2 = new TegCanvasText(
		                text,
		                4.0, 124.0,
		                -1.0,
		                TEG_CANVAS_ANCHOR_NORTH_WEST,
		                HELVETICA_10_FONT,
		                "brown");
		canvas->get_root()->add_child(imagetxt2);
	}

	gtk_widget_show(canvas->get_widget());

	return TEG_STATUS_SUCCESS;
}

TEG_STATUS mission_view_fake_number(GtkWidget *frame, int mission)
{
	if(mission_load() != TEG_STATUS_SUCCESS) {
		return TEG_STATUS_ERROR;
	}

	int width = gdk_pixbuf_get_width(tar_mission);
	int height = gdk_pixbuf_get_height(tar_mission);

	auto *fcanvas = new TegCanvas();
	gtk_widget_set_size_request(fcanvas->get_widget(), width, height);
	fcanvas->set_bounds(0, 0, width, height);

	auto *bg_image = new TegCanvasImage(tar_mission, 0.0, 0.0);
	fcanvas->get_root()->add_child(bg_image);

	g_object_unref(tar_mission);
	tar_mission = NULL;

	auto *text1 = new TegCanvasText(
	    missions_get_name(mission).c_str(),
	    4.0, 10.0,
	    -1.0,
	    TEG_CANVAS_ANCHOR_NORTH_WEST,
	    HELVETICA_12_FONT,
	    "brown");
	fcanvas->get_root()->add_child(text1);

	char *text = _("[Accomplished mission]");

	auto *text2 = new TegCanvasText(
	    text,
	    4.0, 124.0,
	    -1.0,
	    TEG_CANVAS_ANCHOR_NORTH_WEST,
	    HELVETICA_10_FONT,
	    "brown");
	fcanvas->get_root()->add_child(text2);

	gtk_container_add(GTK_CONTAINER(frame), fcanvas->get_widget());

	return TEG_STATUS_SUCCESS;
}

void mission_view_cb(GtkDialog *dialog, gint id, gpointer data)
{
	int last = missions_cant();
	int first_mission;

	if(id < 1) {
		gtk_widget_destroy(GTK_WIDGET(dialog));
		return;
	}

	if(mission_number == -1) {
		return;
	}

	first_mission = g_game.with_common_mission ? MISSION_COMMON : MISSION_COMMON + 1;

	switch(id) {
	case 1:
		mission_number--;
		if(mission_number < first_mission) {
			mission_number = last -1;
		}
		break;
	case 2:
		mission_number++;
		if(mission_number >  last-1) {
			mission_number = first_mission;
		}
	default:
		break;
	}

	mission_view_number(GTK_WIDGET(dialog));
}

/* funciones de creacion */
void mission_view()
{
	GtkWidget *dialog=NULL;


	if(g_game.secret_mission < 0) {
		textmsg(M_INF, _("Requesting a mission..."));
		out_missions();
		return;
	}

	mission_number = g_game.secret_mission;

	if(tar_mission == NULL) {
		if(mission_load() != TEG_STATUS_SUCCESS) {
			textmsg(M_INF, _("Your mission is: %s"), missions_get_name(mission_number));
			return;
		}
	}


	dialog = teg_dialog_new(_("Secret mission"), _("Your mission"));
	gtk_dialog_add_buttons(GTK_DIALOG(dialog), _("_Previous"), 1,
	                       _("_Next"), 2, _("_Close"), 0, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), 2);

	/* signals de los botones */
	g_signal_connect(dialog, "response",
	                 G_CALLBACK(mission_view_cb), NULL);
	/* create picture of card (canvas with labels) */

	if(g_game.secret_mission == MISSION_CONQWORLD) {
		gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), 1, FALSE);
		gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), 2, FALSE);
	} else {
		gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), 1, TRUE);
		gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), 2, TRUE);
	}
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), 0);

	mission_view_number(dialog);
	gtk_dialog_run(GTK_DIALOG(dialog));
}

}
