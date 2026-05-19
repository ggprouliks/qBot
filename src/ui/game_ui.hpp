
#pragma once

#include "../includes.hpp"
#include "button_edit_layer.hpp"
#include "record_layer.hpp"

class Interface {

  public:
    static void openButtonEditor(CCObject* sender) {
        ButtonEditLayer* layer = ButtonEditLayer::create();
        if (!layer) {
            FLAlertLayer::create("Error", "Failed to open the button editor, try again later.", "OK")->show();
            return;
        }
        layer->m_noElasticity = true;
        layer->show();
    }

    static void addLabels(PlayLayer* pl);

    static void addButtons(PlayLayer* pl);

    static void updateLabels();

    static void updateButtons();
};
