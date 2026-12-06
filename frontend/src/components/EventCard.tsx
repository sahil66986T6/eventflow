import React from 'react';
import { Link } from 'react-router-dom';
import { Calendar, MapPin, Users, ArrowRight } from 'lucide-react';
import { EventItem } from '../types';
import { StatusBadge } from './StatusBadge';

export function formatDateTime(iso: string) {
  if (!iso) return '';
  const d = new Date(iso);
  if (isNaN(d.getTime())) return iso;
  return d.toLocaleDateString('en-US', { month: 'short', day: 'numeric', year: 'numeric' }) +
    ' · ' +
    d.toLocaleTimeString('en-US', { hour: 'numeric', minute: '2-digit' });
}

export const EventCard: React.FC<{ event: EventItem }> = ({ event }) => {
  const pct = Math.min(100, Math.round((event.totalSold / Math.max(1, event.maxCapacity)) * 100));

  return (
    <Link
      to={`/events/${event.id}`}
      className="group flex flex-col bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl overflow-hidden shadow-sm hover:shadow-md hover:border-indigo-300 dark:hover:border-indigo-700 transition-all"
    >
      <div className="relative h-44 bg-slate-900 overflow-hidden">
        <img
          src={event.imageUrl || '/images/events/tech.svg'}
          alt={event.title}
          className="w-full h-full object-cover group-hover:scale-[1.02] transition-transform duration-300"
        />
        <div className="absolute top-3 left-3 flex items-center gap-2">
          <StatusBadge status={event.status} />
          <span className="px-2.5 py-0.5 rounded-full text-xs font-medium bg-slate-900/75 text-white backdrop-blur-sm">
            {event.category}
          </span>
        </div>
        {typeof event.minPrice === 'number' && (
          <div className="absolute bottom-3 right-3 px-2.5 py-1 rounded-lg text-xs font-semibold bg-white/95 dark:bg-slate-900/95 text-slate-900 dark:text-white shadow">
            {event.minPrice === 0 ? 'Free' : `From $${event.minPrice}`}
          </div>
        )}
      </div>

      <div className="flex-1 p-5 flex flex-col">
        <h3 className="text-base font-semibold text-slate-900 dark:text-white group-hover:text-indigo-600 dark:group-hover:text-indigo-400 line-clamp-1">
          {event.title}
        </h3>
        <p className="mt-1.5 text-sm text-slate-600 dark:text-slate-400 line-clamp-2 flex-1">
          {event.description}
        </p>

        <div className="mt-4 space-y-1.5 text-xs text-slate-500 dark:text-slate-400">
          <div className="flex items-center gap-2">
            <Calendar className="w-3.5 h-3.5 text-slate-400 shrink-0" />
            <span className="truncate">{formatDateTime(event.startTime)}</span>
          </div>
          <div className="flex items-center gap-2">
            <MapPin className="w-3.5 h-3.5 text-slate-400 shrink-0" />
            <span className="truncate">{event.venueName} · {event.venueLocation}</span>
          </div>
        </div>

        <div className="mt-4 pt-3 border-t border-slate-100 dark:border-slate-800">
          <div className="flex items-center justify-between text-xs mb-1.5">
            <span className="flex items-center gap-1 text-slate-600 dark:text-slate-300 font-medium">
              <Users className="w-3.5 h-3.5" />
              {event.totalSold} / {event.maxCapacity} registered
            </span>
            <span className={event.spotsRemaining === 0 ? 'text-amber-600 font-semibold' : 'text-slate-500'}>
              {event.spotsRemaining === 0 ? 'Waitlist open' : `${event.spotsRemaining} left`}
            </span>
          </div>
          <div className="w-full h-1.5 bg-slate-100 dark:bg-slate-800 rounded-full overflow-hidden">
            <div
              className={`h-full rounded-full ${pct >= 95 ? 'bg-amber-500' : 'bg-indigo-600'}`}
              style={{ width: `${pct}%` }}
            />
          </div>
          <div className="mt-3 flex items-center justify-end text-xs font-medium text-indigo-600 dark:text-indigo-400">
            View details <ArrowRight className="w-3.5 h-3.5 ml-1" />
          </div>
        </div>
      </div>
    </Link>
  );
};
