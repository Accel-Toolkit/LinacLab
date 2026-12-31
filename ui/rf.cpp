#include "window.h"
using namespace ui;
void Window::buildRF(QVBoxLayout *host){
    const auto s=section(),rf=s["rf"].toObject(),tube=s["tube_profile"].toObject();
    const bool mapped=s.contains("map");
    auto *row=horizontal(nullptr);host->addLayout(row);
    QStringList names={"Field model","Phase && limits","RF power","Program","Transit time factor"};
    for(int i:{0,transitPage,1,2,3}){
        auto *b=btn(names[i],i==transitPage?"results":"");b->setCheckable(true);b->setChecked(i==rfPage);row->addWidget(b);
        if(i==transitPage)b->setToolTip("Preview the selected cavity before running the design");
        connect(b,&QPushButton::clicked,this,[this,i]{rfPage=i;queue();});
    }
    row->addStretch();
    if(rfPage==transitPage){buildTransit(host);return;}
    auto command=[this](QVBoxLayout *host,QString label,QString glyph,std::function<void()> fn){
        auto *b=btn(label,glyph);host->addWidget(b);connect(b,&QPushButton::clicked,this,[this,fn]{action(fn);});
    };
    auto *cards=horizontal(nullptr,0,16);host->addLayout(cards);
    if(rfPage==0){
        auto *a=card(cards,mapped?"Axial field map":"Analytic field","rf");
        field(a,"Frequency","frequency_mhz","MHz");field(a,"Geometric β","beta_g");
        field(a,"Gradient","gradient_mv_m","MV/m");
        if(!mapped){
            field(a,"Cells per cavity","cells","",2);select(a,"Mode","mode_rf","pi=π mode|zero=Zero mode","pi");
            field(a,"Tube radius","radius_m","mm",{},1000);field(a,"Tube fraction","tube_fraction","",0);
        }else{
            auto map=s["map"].toObject();hint(a,QString("%1 samples over %2 m").arg(map["values"].toArray().size()).arg(val(map["length"])));
            command(a,"Use analytic field","rf",[this]{setValue("map",{},true);});
        }
        auto *b=card(cards,"Drift tubes","ruler");
        if(mapped)hint(b,"The imported axial field determines the field shape. Set the cold aperture under Sections.");
        else {
            auto *toggle=new QCheckBox("Separate tube dimensions");toggle->setChecked(s.contains("tube_profile"));b->addWidget(toggle);
            connect(toggle,&QCheckBox::clicked,this,[this](bool enabled){setValue("tube_profile",enabled?QJsonValue(Obj{}):QJsonValue(),true);});
            if(s.contains("tube_profile")){
                if(tube.contains("radii_m")||tube.contains("fractions")){
                    hint(b,"This profile uses individual tube arrays. Edit the section to change each tube.");
                    command(b,"Edit tube arrays","more",[this]{editRaw("section");});
                }else{
                    for(QString prefix:{"input","central","output"}){
                        field(b,pretty(prefix)+" radius","tube_profile."+prefix+"_radius_m","mm",s["radius_m"],1000);
                        field(b,pretty(prefix)+" fraction","tube_profile."+prefix+"_fraction","",s["tube_fraction"].toDouble());
                    }
                }
                field(b,"Fringe per end","tube_profile.fringe_m","mm",{},1000);
            }else hint(b,"Use separate input, central and output dimensions to model asymmetric tubes and the fringe at each end.");
        }
        auto *c=card(cards,"Field exchange","open");
        command(c,"Import 1D map…","open",[this]{loadField();});
        command(c,"Export EDZ…","export",[this]{exportField(true);});
        command(c,"Export axis CSV…","export",[this]{exportField(false);});
        hint(c,"Use a binary or ASCII EDZ file, or a uniformly spaced z and E table. Imported samples are saved in the project.");
        auto *more=btn("Phase && limits","right");c->addWidget(more);
        connect(more,&QPushButton::clicked,this,[this]{rfPage=1;queue();});
        a->addStretch();b->addStretch();c->addStretch();
    }else if(rfPage==1){
        auto *a=card(cards,"Synchronous phase","rf");
        select(a,"Law","phase_law","ramp=Linear ramp|acceptance=Phase acceptance|longitudinal=Bucket area","ramp",[this](QString law){
            auto s=section();s["phase_law"]=law;if(law!="longitudinal")s.remove("acceptance_continuity");setSection(s,true);
        });
        field(a,"Initial phase","phase_start_deg","°");field(a,"Final phase","phase_end_deg","°");
        field(a,"Phase limit","phase_max_deg","°");
        if(s["phase_law"].toString("ramp")=="ramp")field(a,"Phase step","phase_step_deg","°");
        else field(a,"Acceptance","acceptance_pct","%",100);
        auto *b=card(cards,"Operating limits","bolt");
        select(b,"RF field","mode","auto=Automatic|fixed=Fixed","auto",[this](QString k){
            auto s=section();
            if(!s.contains("settings")){
                s["mode"]=k;if(k=="fixed"){s["finish"]="whole";s.remove("balance_goal");}
                setSection(s,true);
            }else queue();
        });
        field(b,"Field scale","scale");field(b,"Beam power","power_limit_kw","kW");field(b,"Phase advance","advance_limit_deg","°");
        field(b,"Advance step","advance_step_deg_m","°/m");field(b,"Entry advance","entry_advance_deg_m","°/m");
        auto *c=card(cards,"Section transition","sections");
        if(index>0){
            QString carry=s["phase_continuity"].toBool()?"phase":s["acceptance_continuity"].toBool()?"area":"none";
            select(c,"Carry over","","none=None|phase=Phase"+QString(s["phase_law"]=="longitudinal"?"|area=Bucket area":""),carry,[this](QString how){
                auto s=section();s["phase_continuity"]=how=="phase";s["acceptance_continuity"]=how=="area";setSection(s,true);
            });
            if(carry=="phase")select(c,"Reference","phase_reference","time=Time|degrees=RF degrees","time");
        }
        flag(c,"Enforce advance continuity","advance_continuity");
        select(c,"On conflict","continuity_policy","reject=Reject|warn=Warn","reject");
        hint(c,index?"Transitions use the solved exit of the preceding section.":"Set a nonzero entry advance to enforce continuity at injection.");
        a->addStretch();b->addStretch();c->addStretch();
    }else if(rfPage==2){
        const bool use=rf.contains("rq_ohm")||rf.contains("stored_j");
        auto *a=card(cards,"Cavity calibration","bolt");
        select(a,"Input","","off=Disabled|rq=R / Q|stored=Stored energy",use?(rf.contains("rq_ohm")?"rq":"stored"):"off",[this](QString k){
            auto r=section()["rf"].toObject();
            if((k=="stored"&&r.contains("stored_j"))||(k=="rq"&&r.contains("rq_ohm")))return;
            if(k=="off")for(auto x:{"rq_ohm","stored_j","ql_mode","ql","ql_steps","ql_max","ql_min","detune_hz","beta_ref","forward_limit_kw","reflected_limit_kw"})r.remove(x);
            else {
                r.remove("rq_ohm");r.remove("stored_j");
                if(k=="rq")r["rq_ohm"]=100.;else r["stored_j"]=1.;
                if(!r.contains("ql")&&!r.contains("ql_min"))r["ql"]=1e6;
            }
            setValue("rf",r,true);
        });
        auto *b=card(cards,"Loaded Q","opt");
        if(use){
            if(rf.contains("rq_ohm"))field(a,"R / Q","rf.rq_ohm","Ω");else field(a,"Stored energy","rf.stored_j","J");
            field(a,"Reference β","rf.beta_ref");field(a,"Detuning","rf.detune_hz","Hz",0);
            field(a,"Forward limit","rf.forward_limit_kw","kW");field(a,"Reflected limit","rf.reflected_limit_kw","kW");
            select(b,"Strategy","rf.ql_mode","fixed=Fixed|scan=Scan","fixed",[this](QString k){
                auto r=section()["rf"].toObject();if(r.value("ql_mode").toString("fixed")==k)return;
                r["ql_mode"]=k;
                if(k=="fixed"){r["ql"]=std::sqrt(r["ql_min"].toDouble()*r["ql_max"].toDouble());for(auto x:{"ql_min","ql_max","ql_steps"})r.remove(x);}
                else {double q=r.take("ql").toDouble();r["ql_min"]=qMax(1.,q/10);r["ql_max"]=qMin(1e14,q*10);r["ql_steps"]=21;}
                setValue("rf",r,true);
            });
            if(rf["ql_mode"]=="scan"){field(b,"Lower bound","rf.ql_min");field(b,"Upper bound","rf.ql_max");field(b,"Steps","rf.ql_steps");}
            else field(b,"Loaded Q","rf.ql");
            hint(b,"Check the calibration against the cavity at its design velocity.");
        }else hint(b,"Select R / Q or stored energy to calculate forward and reflected power.");
        auto *c=card(cards,"Surface field","rf");
        select(c,"Model","","off=Disabled|ratio=Peak ratio|fit=β fit",rf.contains("peak_ratio")?"ratio":rf.contains("k1")?"fit":"off",[this](QString k){
            auto r=section()["rf"].toObject();
            if((k=="ratio"&&r.contains("peak_ratio"))||(k=="fit"&&r.contains("k1")))return;
            for(auto x:{"k1","k2","peak_ratio"})r.remove(x);
            if(k=="ratio")r["peak_ratio"]=2.;else if(k=="fit"){r["k1"]=1.;r["k2"]=1.;}else r.remove("surface_limit_mv_m");
            setValue("rf",r,true);
        });
        if(rf.contains("peak_ratio"))field(c,"Peak ratio","rf.peak_ratio");
        else if(rf.contains("k1")){field(c,"Coefficient k₁","rf.k1");field(c,"Coefficient k₂","rf.k2");}
        if(rf.contains("k1")||rf.contains("peak_ratio"))field(c,"Peak limit","rf.surface_limit_mv_m","MV/m");
        a->addStretch();b->addStretch();c->addStretch();
    }else{
        auto *a=card(cards,"Section program","clock");
        command(a,"Import CSV…","open",[this]{loadField(true);});
        auto *b=card(cards,"Sampling","layout");
        if(s.contains("program")){
            const auto p=s["program"].toObject();const Arr cols=p["columns"].toArray();QStringList labels;
            for(auto k:cols)labels<<pretty(k.toString());
            command(a,"Edit program…","more",[this]{editRaw("program");});
            command(a,"Export CSV…","export",[this]{save(QFileDialog::getSaveFileName(this,"Save program","program.csv","CSV (*.csv)"),ll::writeProgram(section()["program"].toObject()));});
            command(a,"Remove program","bin",[this]{setValue("program",{},true);});
            select(b,"Interpolation","program.interpolation","linear=Linear|hold=Hold","linear");
            if(cols.contains("advance_deg_m"))flag(b,"Match programmed advance","program.match_advance");
            const Arr rows=p["rows"].toArray();auto *table=new QTableWidget(int(rows.size()),int(cols.size()));table->setHorizontalHeaderLabels(labels);
            table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);table->setAlternatingRowColors(true);
            for(int i=0;i<rows.size();i++)for(int j=0;j<cols.size();j++)table->setItem(i,j,new QTableWidgetItem(val(rows.at(i).toArray().at(j))));
            table->setMinimumHeight(180);host->addWidget(table);
        }else{
            command(a,"Create program…","plus",[this]{editRaw("program");});
            hint(b,"Choose period, distance, energy or β. Program gradient, longitudinal advance per metre and transverse advance per period or per metre.");
        }
        a->addStretch();b->addStretch();
    }
}
