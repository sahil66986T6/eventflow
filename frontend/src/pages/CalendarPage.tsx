import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { ChevronLeft, ChevronRight } from 'lucide-react';
import { apiFetch } from '../services/api';
import { EventItem } from '../types';
import { StatusBadge } from '../components/StatusBadge';

export const CalendarPage: React.FC = () => {
  const [events, setEvents] = useState<EventItem[]>([]);
  const [currentMonth, setCurrentMonth] = useState(() => {
    const now = new Date();
    return new Date(now.getFullYear(), now.getMonth(), 1);
  });
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    apiFetch<{ events: EventItem[] }>('/api/events')
      .then((res) => setEvents(res.events))
      .finally(() => setLoading(false));
  }, []);

  const year = currentMonth.getFullYear();
  const month = currentMonth.getMonth();
  const daysInMonth = new Date(year, month + 1, 0).getDate();
  const startDay = new Date(year, month, 1).getDay();

  const cells: (number | null)[] = [];
  for (let i = 0; i < startDay; i++) cells.push(null);
  for (let d = 1; d <= daysInMonth; d++) cells.push(d);

  const eventsOnDay = (day: number) => {
    const key = `${year}-${String(month + 1).padStart(2, '0')}-${String(day).padStart(2, '0')}`;
    return events.filter((e) => e.startTime.startsWith(key));
  };

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading schedule...</div>;

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Scheduling Calendar</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Monthly schedule across all venues and organizers.</p>
        </div>
        <div className="flex items-center gap-2">
          <button
            onClick={() => setCurrentMonth(new Date(year, month - 1, 1))}
            className="p-2 rounded-lg border border-slate-200 dark:border-slate-700 hover:bg-slate-100 dark:hover:bg-slate-800"
          >
            <ChevronLeft className="w-4 h-4" />
          </button>
          <span className="px-3 text-sm font-semibold min-w-[140px] text-center">
            {currentMonth.toLocaleDateString('en-US', { month: 'long', year: 'numeric' })}
          </span>
          <button
            onClick={() => setCurrentMonth(new Date(year, month + 1, 1))}
            className="p-2 rounded-lg border border-slate-200 dark:border-slate-700 hover:bg-slate-100 dark:hover:bg-slate-800"
          >
            <ChevronRight className="w-4 h-4" />
          </button>
        </div>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl overflow-hidden shadow-sm">
        <div className="grid grid-cols-7 border-b border-slate-200 dark:border-slate-800 bg-slate-50 dark:bg-slate-800/50 text-xs font-semibold text-slate-500">
          {['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'].map((d) => (
            <div key={d} className="p-2.5 text-center">{d}</div>
          ))}
        </div>
        <div className="grid grid-cols-7 divide-x divide-y divide-slate-100 dark:divide-slate-800">
          {cells.map((day, idx) => {
            const dayEvents = day ? eventsOnDay(day) : [];
            return (
              <div key={idx} className="min-h-[100px] p-2 bg-white dark:bg-slate-900">
                {day && (
                  <>
                    <span className="text-xs font-semibold text-slate-500">{day}</span>
                    <div className="mt-1 space-y-1">
                      {dayEvents.map((ev) => (
                        <Link
                          key={ev.id}
                          to={`/events/${ev.id}`}
                          className="block px-1.5 py-1 rounded text-[11px] font-medium bg-indigo-50 dark:bg-indigo-950/60 text-indigo-700 dark:text-indigo-300 truncate hover:bg-indigo-100"
                          title={`${ev.title} (${ev.venueName})`}
                        >
                          {ev.title}
                        </Link>
                      ))}
                    </div>
                  </>
                )}
              </div>
            );
          })}
        </div>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-3">Upcoming Agenda</h2>
        <div className="space-y-2">
          {events.filter((e) => e.status === 'ONGOING' || e.status === 'PUBLISHED').slice(0, 8).map((ev) => (
            <Link
              key={ev.id}
              to={`/events/${ev.id}`}
              className="flex items-center justify-between p-3 rounded-lg border border-slate-100 dark:border-slate-800 hover:border-indigo-300 text-xs"
            >
              <div>
                <p className="font-semibold text-slate-900 dark:text-white">{ev.title}</p>
                <p className="text-slate-500">{ev.startTime.replace('T', ' ').slice(0, 16)} · {ev.venueName}</p>
              </div>
              <StatusBadge status={ev.status} />
            </Link>
          ))}
        </div>
      </div>
    </div>
  );
};
