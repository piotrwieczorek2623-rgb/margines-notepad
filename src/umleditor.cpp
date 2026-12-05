#include "uml.h"
#include "theme.h"

namespace {
void reverseUml(Object &edge) {
    edge.pos+=edge.end;edge.end=-edge.end;
    std::swap(edge.from,edge.to);std::swap(edge.fromAnchor,edge.toAnchor);
    std::swap(edge.uml.autoFrom,edge.uml.autoTo);
    std::swap(edge.uml.startMultiplicity,edge.uml.endMultiplicity);
    std::swap(edge.uml.startRole,edge.uml.endRole);
    std::swap(edge.uml.startOffset,edge.uml.endOffset);
    std::reverse(edge.uml.waypoints.begin(),edge.uml.waypoints.end());
}
void manualRoute(Object &edge) {
    if(edge.uml.manual) return;
    edge.uml.manual=true;
    edge.uml.waypoints=edge.routed.mid(1,qMax(0,edge.routed.size()-2));
}
}

void CanvasManager::previewUml(const Object &value) {
    auto previewDoc=doc;
    if(auto *draft=previewDoc.find(value.id)) *draft=value;
    previewDoc.resolve();
    for(const auto &o:std::as_const(previewDoc.objects))
        if(o.id==value.id || o.connector())
            if(auto *visual=item(o.id)) visual->updateObject(o);
    viewport()->update();
}

void CanvasManager::editUml(Object value,int focus) {
    if(value.locked) return;
    const bool edge=umlEdge(value.kind);
    QDialog panel(this);
    panel.setWindowTitle(edge?"Relacja UML":kindName(value.kind));
    QVBoxLayout layout(&panel);
    QFormLayout form;
    layout.addLayout(&form);
    auto render=[&]{
        if(!edge) fitUml(value);
        previewUml(value);
    };
    auto line=[&](QString label,QString &current){
        auto *input=new QLineEdit(current);
        form.addRow(label,input);
        connect(input,&QLineEdit::textChanged,&panel,[&](const QString &text){current=text;render();});
        return input;
    };
    auto toggle=[&](QString label,bool &current){
        auto *input=new QCheckBox(label); input->setChecked(current); form.addRow(input);
        connect(input,&QCheckBox::toggled,&panel,[&](bool on){current=on;render();});
    };
    auto number=[&](QString label,qreal lo,qreal hi,qreal step,qreal &current){
        auto *input=new QDoubleSpinBox;input->setRange(lo,hi);input->setSingleStep(step);input->setValue(current);
        form.addRow(label,input);
        connect(input,&QDoubleSpinBox::valueChanged,&panel,[&](qreal next){current=next;render();});
    };
    auto *style=new QComboBox;
    style->addItems({"Neutralny","Niebieski","Zielony","Bursztynowy","Fioletowy"});
    style->setCurrentIndex(value.uml.style); form.addRow("Styl",style);
    connect(style,&QComboBox::currentIndexChanged,&panel,[&](int n){value.uml.style=n;render();});
    number("Grubość linii",.5,12,.25,value.width);
    auto *color=new QPushButton(value.uml.border.isValid()?value.uml.border.name():"Ze stylu");
    form.addRow("Kolor linii",color);
    connect(color,&QPushButton::clicked,&panel,[&]{
        const auto old=value.uml.border;
        QColorDialog picker(old.isValid()?old:palette().color(QPalette::Text),&panel);
        connect(&picker,&QColorDialog::currentColorChanged,&panel,[&](QColor c){if(c.isValid()) {value.uml.border=c;render();}});
        value.uml.border=picker.exec()==QDialog::Accepted?picker.selectedColor():old;
        color->setText(value.uml.border.isValid()?value.uml.border.name():"Ze stylu");
        render();
    });
    auto *resetColor=new QToolButton;resetColor->setText("Przywróć kolor ze stylu");
    form.addRow(resetColor);
    connect(resetColor,&QToolButton::clicked,&panel,[&]{value.uml.border=QColor();color->setText("Ze stylu");render();});
    QWidget *target=nullptr;
    if(edge) {
        auto *name=line("Nazwa relacji",value.label);
        target=name;
        const std::array<QLineEdit*,4> ends{
            line("Krotność początku",value.uml.startMultiplicity),line("Rola na początku",value.uml.startRole),
            line("Krotność końca",value.uml.endMultiplicity),line("Rola na końcu",value.uml.endRole)
        };
        auto *kind=new QComboBox;
        for(int n=int(Kind::UmlInheritance);n<=int(Kind::UmlRealization);++n) {
            const auto relation=Kind(n);
            kind->addItem(umlIcon(relation,dark),kindName(relation),n);
        }
        kind->setCurrentIndex(int(value.kind)-int(Kind::UmlInheritance));form.addRow("Relacja",kind);
        connect(kind,&QComboBox::currentIndexChanged,&panel,[&](int n){value.kind=Kind(kind->itemData(n).toInt());render();});
        auto *route=new QComboBox;route->addItems({"Prosta · Straight","Ortogonalna · Orthogonal","Krzywa · Curved"});
        route->setCurrentIndex(value.route);form.addRow("Przebieg",route);
        connect(route,&QComboBox::currentIndexChanged,&panel,[&](int n){value.route=n;render();});
        number("Promień zakrętów",0,40,1,value.uml.radius);
        number("Krzywizna",.05,1,.05,value.uml.curvature);
        auto *manual=new QCheckBox("Ręczna trasa");manual->setChecked(value.uml.manual);form.addRow(manual);
        connect(manual,&QCheckBox::toggled,&panel,[&](bool on){
            if(on) {
                if(auto *visual=item(value.id)) value.routed=visual->data.routed;
                manualRoute(value);
            } else value.uml.manual=false;
            render();
        });
        auto *reverse=new QPushButton("Odwróć relację");
        form.addRow(reverse);
        connect(reverse,&QPushButton::clicked,&panel,[&,ends]{
            reverseUml(value);
            const QString texts[]={value.uml.startMultiplicity,value.uml.startRole,value.uml.endMultiplicity,value.uml.endRole};
            for(size_t i=0;i<ends.size();++i) {QSignalBlocker block(ends[i]);ends[i]->setText(texts[i]);}
            render();
        });
    } else {
        const auto node=value.kind;
        if(node!=Kind::UmlAttributes && node!=Kind::UmlMethods && node!=Kind::UmlComment) line("Stereotyp",value.uml.stereotype);
        if(node==Kind::UmlClass || node==Kind::UmlAbstract || node==Kind::UmlInterface || node==Kind::UmlEnum || node==Kind::UmlObject)
            toggle("Pokaż atrybuty",value.uml.showAttributes);
        if(node==Kind::UmlClass || node==Kind::UmlAbstract || node==Kind::UmlInterface)
            toggle("Pokaż metody",value.uml.showMethods);
        toggle("Pokaż cień",value.uml.shadow);
        auto *font=new QFontComboBox; if(!value.uml.family.isEmpty()) font->setCurrentFont(QFont(value.uml.family));
        form.addRow("Czcionka",font);
        connect(font,&QFontComboBox::currentFontChanged,&panel,[&](const QFont &f){value.uml.family=f.family();render();});
        auto *size=new QSpinBox;size->setRange(8,36);size->setValue(value.uml.fontSize);form.addRow("Rozmiar czcionki",size);
        connect(size,&QSpinBox::valueChanged,&panel,[&](int n){value.uml.fontSize=n;render();});
        auto *tabs=new QTabWidget;layout.addWidget(tabs,1);
        auto part=[&](int index,QString title,QString &html){
            auto *editor=new QTextEdit;
            editor->setAcceptRichText(false);
            editor->setHtml(html);
            editor->setTabChangesFocus(false);
            tabs->addTab(editor,title);
            connect(editor,&QTextEdit::textChanged,&panel,[&,editor]{html=editor->toHtml();render();});
            if(index==focus) {tabs->setCurrentWidget(editor); target=editor;}
        };
        if(node!=Kind::UmlAttributes && node!=Kind::UmlMethods) part(0,node==Kind::UmlComment?"Komentarz":"Nazwa",value.uml.name);
        if(node!=Kind::UmlMethods && node!=Kind::UmlComment && node!=Kind::UmlPackage) part(1,node==Kind::UmlEnum?"Wartości":"Atrybuty",value.uml.attributes);
        if(node==Kind::UmlMethods || node==Kind::UmlClass || node==Kind::UmlAbstract || node==Kind::UmlInterface) part(2,"Metody",value.uml.methods);
        if(!target) target=tabs->currentWidget();
        auto *row=new QHBoxLayout;layout.addLayout(row);
        auto *visibility=new QToolButton;visibility->setText("Widoczność");visibility->setPopupMode(QToolButton::InstantPopup);
        auto *symbols=new QMenu(visibility);visibility->setMenu(symbols);row->addWidget(visibility);
        for(const auto &[symbol,name]:std::initializer_list<std::pair<QString,QString>>{
            {"+","public"},{"-","private"},{"#","protected"},{"~","package"}}) {
            symbols->addAction(symbol+" "+name,&panel,[tabs,symbol]{
                auto *editor=qobject_cast<QTextEdit*>(tabs->currentWidget());
                auto c=editor->textCursor();c.movePosition(QTextCursor::StartOfBlock);
                auto prefix=c; prefix.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor,2);
                if(prefix.selectedText().size()==2 && QString("+-#~").contains(prefix.selectedText().front()) && prefix.selectedText().endsWith(' '))
                    c=prefix;
                c.insertText(symbol+" ");editor->setTextCursor(c);editor->setFocus();
            });
        }
        for(const bool italic:{true,false}) {
            auto *button=new QToolButton;button->setText(italic?"Kursywa":"Statyczny");row->addWidget(button);
            connect(button,&QToolButton::clicked,&panel,[tabs,italic]{
                auto *editor=qobject_cast<QTextEdit*>(tabs->currentWidget());
                auto cursor=editor->textCursor();
                if(!cursor.hasSelection()) {
                    cursor.movePosition(QTextCursor::StartOfBlock);
                    cursor.movePosition(QTextCursor::EndOfBlock,QTextCursor::KeepAnchor);
                }
                QTextCharFormat style;
                if(italic) style.setFontItalic(!cursor.charFormat().fontItalic());
                else style.setFontUnderline(!cursor.charFormat().fontUnderline());
                cursor.mergeCharFormat(style);editor->setFocus();
            });
        }
        row->addStretch();
    }
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout.addWidget(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&panel,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&panel,&QDialog::reject);
    panel.resize(edge?395:480,edge?panel.sizeHint().height():550);
    panel.move(mapToGlobal(QPoint(12,65)));
    if(target) target->setFocus();
    if(panel.exec()!=QDialog::Accepted) {sync();return;}
    const auto before=doc;
    if(auto *o=doc.find(value.id)) {
        *o=value;
        commit(before,edge?"Edytuj relację UML":"Edytuj obiekt UML");
    }
}

void CanvasManager::changeUmlRoute(const QString &id,int action,QPointF point) {
    const auto before=doc;
    auto *edge=doc.find(id);
    if(!edge || !umlEdge(edge->kind) || edge->locked) return;
    switch(action) {
    case 0: edge->uml.manual=false;break;
    case 1: manualRoute(*edge);break;
    case 2: edge->uml.manual=false;edge->uml.waypoints.clear();edge->route=1;edge->uml.radius=9;edge->uml.curvature=.32;break;
    case 3: edge->from.clear();edge->uml.autoFrom=false;break;
    case 4: edge->to.clear();edge->uml.autoTo=false;break;
    case 5: reverseUml(*edge);break;
    case 6: {
        manualRoute(*edge);
        QVector<QPointF> route{edge->pos};route+=edge->uml.waypoints;route.append(edge->pos+edge->end);
        int index=0;qreal distance=std::numeric_limits<qreal>::max();
        QPointF nearest=point;
        for(int i=1;i<route.size();++i) {
            const auto axis=route[i]-route[i-1];
            const auto metric=QPointF::dotProduct(axis,axis);
            if(metric<.01) continue;
            const auto projected=route[i-1]+qBound(.05,QPointF::dotProduct(point-route[i-1],axis)/metric,.95)*axis;
            const auto d=QLineF(projected,point).length();
            if(d<distance) {distance=d;index=i-1;nearest=projected;}
        }
        edge->uml.waypoints.insert(index,nearest);
        break;
    }
    case 7: {
        auto &points=edge->uml.waypoints;
        const auto found=std::min_element(points.begin(),points.end(),[&](QPointF a,QPointF b){
            return QLineF(point,a).length()<QLineF(point,b).length();});
        if(found==points.end()) return;
        points.erase(found);
        break;
    }
    }
    commit(before,"Zmień przebieg relacji UML");
}
