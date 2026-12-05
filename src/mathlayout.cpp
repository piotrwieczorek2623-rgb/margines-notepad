#include "mathlayout.h"
#include <QHash>
#include <QList>
#include <cmath>
#include <optional>

struct MathLayout::Box {
    struct Run { QPointF baseline; QString text; QFont font; };
    qreal width=0, ascent=0, descent=0;
    QList<Run> runs;
    QList<QLineF> rules;
    void overlay(const Box &other,QPointF position) {
        for(auto run : other.runs) { run.baseline+=position; runs.append(run); }
        for(auto rule : other.rules) { rule.translate(position); rules.append(rule); }
        width=qMax(width,position.x()+other.width);
        ascent=qMax(ascent,other.ascent-position.y());
        descent=qMax(descent,other.descent+position.y());
    }
    void append(const Box &other) { overlay(other,{width,0}); }
};

class MathLayout::Parser {
public:
    explicit Parser(QStringView source):source(source) {}
    Box row(int level,QChar stop={}) {
        Box result;
        while(index<source.size() && (stop.isNull() || source[index]!=stop)) {
            if(level>24) {
                result.append(glyph(source[index++],level));
                continue;
            }
            auto base=atom(level);
            std::optional<Box> upper,lower;
            while(index<source.size() && (source[index]=='_' || source[index]=='^')) {
                const auto op=source[index++];
                auto script=atom(level+1);
                if(op=='_') lower=std::move(script); else upper=std::move(script);
            }
            const auto x=base.width+1;
            const auto top=base.ascent;
            const auto bottom=base.descent;
            if(upper) base.overlay(*upper,{x,-qMax(top*.62,upper->descent+2)});
            if(lower) base.overlay(*lower,{x,qMax(bottom+3,lower->ascent*.66)});
            result.append(base);
        }
        if(!stop.isNull() && index<source.size()) ++index;
        return result;
    }
private:
    QStringView source;
    qsizetype index=0;
    static Box glyph(QString text,int level) {
        QFont font("Serif");
        font.setPixelSize(qMax(9,qRound(24*std::pow(.74,level))));
        const QFontMetricsF metrics(font);
        const auto bounds=metrics.tightBoundingRect(text);
        Box b;
        const auto offset=qMax(0.,-bounds.left());
        b.width=qMax(metrics.horizontalAdvance(text),bounds.right())+offset;
        b.ascent=qMax(metrics.ascent()*.75,-bounds.top());
        b.descent=qMax(metrics.descent()*.5,bounds.bottom());
        b.runs.append({{offset,0},std::move(text),font});
        return b;
    }
    Box atom(int level) {
        if(index>=source.size()) return {};
        const auto ch=source[index++];
        if(level>24) return glyph(QString(ch),level);
        if(ch=='{') return row(level,'}');
        if(ch=='$') return {};
        if(ch!='\\') {
            if(ch.isHighSurrogate() && index<source.size() && source[index].isLowSurrogate())
                return glyph(QString(ch)+source[index++],level);
            return glyph(QString(ch),level);
        }
        const auto start=index;
        while(index<source.size() && source[index].isLetter()) ++index;
        if(index==start) {
            if(index>=source.size()) return glyph("\\",level);
            const auto escaped=source[index++];
            return glyph(escaped==',' || escaped==';' ? QString(" ") : QString(escaped),level);
        }
        const auto name=source.sliced(start,index-start).toString();
        while(index<source.size() && source[index].isSpace()) ++index;
        if(name=="left" || name=="right") return {};
        if(name=="frac" || name=="dfrac" || name=="tfrac") {
            const auto numerator=atom(level+1);
            const auto denominator=atom(level+1);
            const qreal width=qMax(numerator.width,denominator.width)+8;
            Box b;
            b.overlay(numerator,{(width-numerator.width)/2,-7-numerator.descent});
            b.overlay(denominator,{(width-denominator.width)/2,denominator.ascent-2});
            b.rules.append(QLineF(1,-5,width-1,-5));
            b.width=width;
            return b;
        }
        if(name=="sqrt") {
            const auto argument=atom(level);
            Box b;
            b.overlay(argument,{16,0});
            b.width+=3;
            b.ascent+=3;
            b.rules.append(QLineF(1,-4,5,-4));
            b.rules.append(QLineF(5,-4,9,argument.descent));
            b.rules.append(QLineF(9,argument.descent,15,-b.ascent));
            b.rules.append(QLineF(15,-b.ascent,b.width,-b.ascent));
            return b;
        }
        if(name=="text" || name=="mathrm" || name=="operatorname") return atom(level);
        static const QHash<QString,QString> symbols{
            {"alpha","α"},{"beta","β"},{"gamma","γ"},{"delta","δ"},{"epsilon","ε"},{"theta","θ"},{"pi","π"},
            {"lambda","λ"},{"mu","μ"},{"rho","ρ"},{"sigma","σ"},{"omega","ω"},{"phi","φ"},{"Gamma","Γ"},
            {"Delta","Δ"},{"Omega","Ω"},{"Sigma","Σ"},{"sum","∑"},{"prod","∏"},{"int","∫"},{"infty","∞"},
            {"times","×"},{"cdot","·"},{"le","≤"},{"leq","≤"},{"ge","≥"},{"geq","≥"},{"neq","≠"},
            {"approx","≈"},{"equiv","≡"},{"rightarrow","→"},{"Rightarrow","⇒"},{"pm","±"},{"partial","∂"},
            {"nabla","∇"},{"in","∈"},{"forall","∀"},{"exists","∃"},{"sin","sin"},{"cos","cos"},{"log","log"},
            {"lim","lim"},{"ln","ln"},{"tan","tan"},{"quad","  "},{"qquad","    "}};
        return glyph(symbols.value(name,"\\"+name),level);
    }
};
MathLayout::MathLayout(const QString &source):box(std::make_unique<Box>()) {
    qreal baseline=0;
    for(const auto &line : source.split('\n')) {
        auto row=Parser(line).row(0);
        baseline+=row.ascent;
        box->overlay(row,{0,baseline});
        baseline+=row.descent+6;
    }
}
MathLayout::~MathLayout()=default;
QSizeF MathLayout::size() const { return {box->width,box->ascent+box->descent}; }
void MathLayout::draw(QPainter &painter,QPointF topLeft,QColor color) const {
    painter.save();
    painter.translate(topLeft);
    painter.setPen(QPen(color,1.15,Qt::SolidLine,Qt::RoundCap));
    for(auto line : box->rules) painter.drawLine(line);
    for(const auto &run : box->runs) {
        painter.setFont(run.font);
        painter.drawText(run.baseline,run.text);
    }
    painter.restore();
}
