{
  "patcher": {
    "fileversion": 1,
    "classnamespace": "box",
    "rect": [100, 100, 590, 420],
    "openrect": [0, 0, 148, 169],
    "devicewidth": 148,
    "openinpresentation": 1,
    "boxes": [
      {
        "box": {
          "id": "obj-1",
          "maxclass": "textedit",
          "varname": "lyrics",
          "numinlets": 1,
          "numoutlets": 4,
          "outlettype": ["", "int", "", ""],
          "patching_rect": [24, 194, 122, 32],
          "presentation": 0,
          "keymode": 0,
          "tabmode": 0,
          "valuemode": 0,
          "wordwrap": 1,
          "parameter_enable": 1,
          "parameter_mappable": 0,
          "annotation": "Stores the lyrics with the Live Set.",
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "Lyrics",
              "parameter_shortname": "Lyrics",
              "parameter_type": 3,
              "parameter_invisible": 1
            }
          }
        }
      },
      {
        "box": {
          "id": "obj-2",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 2,
          "outlettype": ["signal", "signal"],
          "patching_rect": [24, 290, 58, 22],
          "text": "plugin~"
        }
      },
      {
        "box": {
          "id": "obj-3",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 2,
          "patching_rect": [24, 338, 58, 22],
          "text": "plugout~"
        }
      },
      {
        "box": {
          "id": "obj-14",
          "maxclass": "panel",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [320, 215, 140, 140],
          "presentation": 1,
          "presentation_rect": [4, 8, 140, 140],
          "background": 1,
          "ignoreclick": 1,
          "mode": 0,
          "rounded": 3,
          "bgcolor": [0.094, 0.094, 0.094, 1],
          "saved_attribute_attributes": {
            "bgfillcolor": { "expression": "themecolor.live_lcd_bg" }
          }
        }
      },
      {
        "box": {
          "id": "obj-15",
          "maxclass": "live.text",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": ["bang", ""],
          "patching_rect": [354, 249, 72, 72],
          "presentation": 1,
          "presentation_rect": [38, 42, 72, 72],
          "ignoreclick": 1,
          "active": 0,
          "usepicture": 1,
          "usesvgviewbox": 1,
          "remapsvgcolors": 1,
          "pictures": ["lyrics-notepad-icon.svg", "lyrics-notepad-icon.svg"],
          "mode": 0,
          "bgcolor": [0, 0, 0, 0],
          "bgoncolor": [0, 0, 0, 0],
          "activebgcolor": [0, 0, 0, 0],
          "activebgoncolor": [0, 0, 0, 0],
          "bordercolor": [0, 0, 0, 0],
          "focusbordercolor": [0, 0, 0, 0],
          "parameter_enable": 0,
          "parameter_mappable": 0,
          "saved_attribute_attributes": {
            "activetextcolor": { "expression": "themecolor.live_lcd_title" },
            "activetextoncolor": { "expression": "themecolor.live_lcd_title" },
            "textcolor": { "expression": "themecolor.live_lcd_title" },
            "textoffcolor": { "expression": "themecolor.live_lcd_title" }
          }
        }
      },
      {
        "box": {
          "id": "obj-16",
          "maxclass": "panel",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [24, 16, 140, 18],
          "presentation": 1,
          "presentation_rect": [4, 153, 140, 13],
          "background": 1,
          "ignoreclick": 1,
          "mode": 0,
          "rounded": 0,
          "border": 1,
          "saved_attribute_attributes": {
            "bgfillcolor": { "expression": "themecolor.live_surface_bg" },
            "bordercolor": { "expression": "themecolor.live_contrast_frame" }
          }
        }
      },
      {
        "box": {
          "id": "obj-4",
          "maxclass": "textbutton",
          "numinlets": 1,
          "numoutlets": 3,
          "outlettype": ["", "", "int"],
          "patching_rect": [24, 16, 140, 18],
          "presentation": 1,
          "presentation_rect": [4, 153, 140, 13],
          "mode": 0,
          "outputmode": 1,
          "usegradient": 0,
          "usebgoncolor": 0,
          "bgcolor": [0, 0, 0, 0],
          "rounded": 0,
          "fontname": "Ableton Sans Small",
          "fontsize": 10,
          "align": 1,
          "textjustification": 1,
          "spacing_x": 3,
          "spacing_y": 0,
          "text": "Open Notepad",
          "texton": "Open Notepad",
          "parameter_enable": 0,
          "parameter_mappable": 0,
          "annotation": "Open the lyrics window.",
          "saved_attribute_attributes": {
            "textcolor": { "expression": "themecolor.live_control_fg" },
            "textoncolor": { "expression": "themecolor.live_control_selection" }
          }
        }
      },
      {
        "box": {
          "id": "obj-5",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [""],
          "patching_rect": [24, 80, 44, 22],
          "text": "open"
        }
      },
      {
        "box": {
          "id": "obj-6",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [""],
          "patching_rect": [24, 124, 152, 22],
          "text": "lyrics-notepad-window-v7"
        }
      },
      {
        "box": {
          "id": "obj-7",
          "maxclass": "v8ui",
          "filename": "lyrics-notepad-native.js",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [""],
          "patching_rect": [320, 167, 142, 30],
          "annotation": "Lyrics, timing and window layout.",
          "textfile": { "filename": "lyrics-notepad-native.js", "flags": 0, "embed": 0, "autowatch": 0 }
        }
      },
      {
        "box": {
          "id": "obj-8",
          "maxclass": "textedit",
          "varname": "lyricsTiming",
          "numinlets": 1,
          "numoutlets": 4,
          "outlettype": ["", "int", "", ""],
          "patching_rect": [172, 194, 150, 32],
          "valuemode": 0,
          "parameter_enable": 1,
          "parameter_mappable": 0,
          "annotation": "Stores the lyric timing with the Live Set.",
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "Lyrics Timing",
              "parameter_shortname": "Timing",
              "parameter_type": 3,
              "parameter_invisible": 1
            }
          }
        }
      },
      {
        "box": {
          "id": "obj-10",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 3,
          "outlettype": ["bang", "int", "int"],
          "patching_rect": [185, 112, 95, 22],
          "text": "live.thisdevice"
        }
      },
      {
        "box": {
          "id": "obj-11",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [""],
          "patching_rect": [185, 150, 70, 22],
          "text": "initialize"
        }
      },
      {
        "box": {
          "id": "obj-12",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": ["", "bang"],
          "patching_rect": [320, 72, 67, 22],
          "text": "live.colors"
        }
      },
      {
        "box": {
          "id": "obj-13",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [""],
          "patching_rect": [320, 112, 54, 22],
          "text": "redraw"
        }
      }
    ],
    "lines": [
      { "patchline": { "source": ["obj-2", 0], "destination": ["obj-3", 0] } },
      { "patchline": { "source": ["obj-2", 1], "destination": ["obj-3", 1] } },
      { "patchline": { "source": ["obj-4", 0], "destination": ["obj-5", 0] } },
      { "patchline": { "source": ["obj-5", 0], "destination": ["obj-6", 0] } },
      { "patchline": { "source": ["obj-6", 0], "destination": ["obj-7", 0] } },
      { "patchline": { "source": ["obj-7", 0], "destination": ["obj-6", 0] } },
      { "patchline": { "source": ["obj-10", 0], "destination": ["obj-11", 0] } },
      { "patchline": { "source": ["obj-11", 0], "destination": ["obj-7", 0] } },
      { "patchline": { "source": ["obj-12", 1], "destination": ["obj-13", 0] } },
      { "patchline": { "source": ["obj-13", 0], "destination": ["obj-7", 0] } }
    ],
    "parameters": {
      "obj-1": ["Lyrics", "Lyrics", 0],
      "obj-8": ["Lyrics Timing", "Timing", 0],
      "inherited_shortname": 1
    },
    "dependency_cache": [
      { "name": "lyrics-notepad-icon.svg", "patcherrelativepath": ".", "type": "svg ", "implicit": 1 },
      { "name": "lyrics-notepad-native.js", "patcherrelativepath": ".", "type": "TEXT", "implicit": 1 },
      { "name": "lyrics-notepad-window-v7.mxe64", "patcherrelativepath": "./build/windows", "type": "mx64", "implicit": 1 }
    ],
    "latency": 0,
    "project": {
      "version": 1,
      "autoorganize": 1,
      "hideprojectwindow": 1,
      "showdependencies": 1,
      "autolocalize": 0,
      "contents": { "patchers": {} },
      "layout": {},
      "searchpath": {},
      "amxdtype": 1633771873,
      "devpathtype": 0,
      "devpath": "."
    },
    "autosave": 0
  }
}
