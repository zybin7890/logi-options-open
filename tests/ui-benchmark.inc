// Injected at the top of interactionTests() in temporary benchmark builds only.
{
    QTemporaryDir sandbox;
    if(!sandbox.isValid())return 201;
    const auto config=sandbox.filePath("mappings.ini");
    if(!writeFile(config,loo_ui::platform::fallbackConfig().toUtf8()))return 202;
    Window ui(config,true,false);
    ui.resize(1240,800);
    ui.show();
    if(!QTest::qWaitForWindowExposed(&ui))return 203;
    auto flush=[]{
        QApplication::processEvents();
        QApplication::sendPostedEvents(nullptr,QEvent::UpdateRequest);
    };
    flush();
    const auto startup=benchmarkClock.nsecsElapsed()/1000;
    const auto click=[](QWidget* w){
        if(!w || !w->isVisible() || !w->isEnabled())qFatal("benchmark control unavailable");
        QTest::mouseClick(w,Qt::LeftButton);
    };
    click(ui.findChild<QToolButton*>("openDevice"));
    click(ui.findChild<QPushButton*>("nav1"));
    QTest::qWait(220);
    auto* tab=ui.findChild<QTabWidget*>("pages")->widget(1);
    auto* actions=tab->findChild<QListWidget*>("actionChoices");
    auto* field=tab->findChild<QLineEdit*>("filterActions");
    auto* back=tab->findChild<QPushButton*>("hotspot_4");
    auto* more=tab->findChild<QPushButton*>("bindingMore");
    QElapsedTimer clock;
    auto open=[&]{
        clock.start();
        click(back);flush();
        click(more);flush();
        if(!actions->isVisible() || !field->isVisible())qFatal("action pane missing");
        return clock.nsecsElapsed()/1000;
    };
    const auto first=open();
    QTest::qWait(220);
    click(tab->findChild<QPushButton*>("closeButtonDrawer"));
    QTest::qWait(220);
    const auto again=open();
    QTest::qWait(220);
    clock.start();
    field->insert("复制");flush();
    const auto search=clock.nsecsElapsed()/1000;
    const auto rows=actions->findItems("复制",Qt::MatchExactly);
    if(rows.size()!=1 || rows.first()->isHidden())return 204;
    for(int i=0;i<actions->count();++i){
        auto* row=actions->item(i);
        if(!row->isHidden() && row!=rows.first() && !row->data(Qt::UserRole).toStringList().isEmpty())return 205;
    }
    actions->scrollToItem(rows.first());flush();
    const auto point=actions->visualItemRect(rows.first()).center();
    clock.start();
    QTest::mouseClick(actions->viewport(),Qt::LeftButton,Qt::NoModifier,point);
    flush();
    const auto binding=clock.nsecsElapsed()/1000;
    while(globalBindings(readFile(config)).value("0053")!="Ctrl+C"){
        if(clock.elapsed()>10000)return 206;
        QTest::qWait(5);
    }
    qInfo()<<"UI_TIMINGS_US"<<startup<<first<<again<<search<<binding<<clock.nsecsElapsed()/1000;
    return 0;
}
